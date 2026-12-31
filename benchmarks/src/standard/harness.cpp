#include "fp_constants.hpp"
#include "kernels.hpp"
#include "shared/batch.hpp"
#include "shared/benchmark_environment.hpp"
#include "shared/campaign_order.hpp"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(__APPLE__) && defined(__x86_64__)
	#include <sys/sysctl.h>
#endif

namespace
{
	using namespace ccm::bench::standard;
#ifdef CCM_BENCHMARK_COMPARISONS
	namespace external = ccm::bench::external;
#endif
	using Buffer = std::unique_ptr<std::byte[], ccm::bench::BatchDeleter>;
	namespace fs = std::filesystem;

	const fs::path corpus_directory{CCM_STANDARD_CORPUS_DIRECTORY};
	constexpr std::size_t batch_size = 4096;
	static_assert(std::endian::native == std::endian::little);

	struct Storage
	{
		std::array<Buffer, 6> buffers;
		Planes views{};

		void allocate(std::size_t i, std::size_t count, Type type)
		{
			if (count > std::numeric_limits<std::size_t>::max() / type.native_bytes)
			{
				throw std::bad_array_new_length{};
			}

			auto * bytes = static_cast<std::byte *>(::operator new[](count * type.native_bytes, std::align_val_t{64}));
			buffers[i].reset(bytes);
			views[i] = bytes;
		}
	};

	struct Dataset
	{
		std::size_t count;
		Storage inputs;
		Storage outputs;
	};

	struct Row
	{
		std::string name;
		const Function * function;
		std::string variant;
		const char * category;
		NativeBinding binding{};
		NativeKernel native{};
		std::string references{"{}"};
		Kernel header{};
		std::string_view profile{"ordinary"};
		std::size_t count{batch_size};
	};

	std::string workload_name(const Function & function, std::string_view profile)
	{
		std::string name{function.name};
		name += '_';
		name += profile;
		return name;
	}

	std::string timing_prefix(const Function & function, std::string_view profile)
	{
		return std::string(function.latency ? "latency/" : "standard/") + function.precision + '/' + workload_name(function, profile) + '/';
	}

	std::vector<Row> timing_rows()
	{
		std::vector<Row> rows;

		for (const auto & function : std::span(functions, function_count))
		{
			const auto prefix = timing_prefix(function, "ordinary");
			const auto begin  = rows.size();
			rows.push_back({prefix + function.variant, &function, function.variant, function.category});
#ifdef CCM_BENCHMARK_COMPARISONS
			std::ostringstream references;

			for (std::size_t i = 0; i < native_providers.size(); ++i)
			{
				const auto provider = native_providers[i];
				const std::string variant{external::name(provider)};
				references << (i == 0 ? '{' : ',') << std::quoted(variant) << ":{";
				const auto & peer = function.native[i];
				const auto source = peer.resolve ? peer.resolve(provider, peer.symbol) : NativeBinding{nullptr, {}, {}, peer.unavailable};
				if (source.address)
				{
					references << "\"function\":" << std::quoted(source.symbol) << ",\"library\":" << std::quoted(source.owner);
					if (provider == external::Provider::openlibm && source.symbol.starts_with("__fpclassify"))
					{
						references << ",\"fp_constants\":{\"FP_INFINITE\":1,\"FP_NAN\":2,\"FP_NORMAL\":4,\"FP_SUBNORMAL\":8,\"FP_ZERO\":16}";
					}

	#ifdef CCM_BENCH_SUITE
					if (rows.size() == begin + 1)
					{
						NativeBinding baseline{source.baseline, peer.entry, "CCMath default", {}};
						rows.push_back({prefix + "ccmath_pointer", &function, "ccmath_pointer", "CCMath via pointer", baseline, peer.kernel});
					}
	#endif

					rows.push_back({prefix + variant, &function, variant, "native library", source, peer.kernel});
				}
				else
				{
					auto reason = source.unavailable;
					std::replace_if(
						reason.begin(),
						reason.end(),
						[](unsigned char c)
						{
							return c < 32;
						},
						' ');
					references << "\"unavailable\":" << std::quoted(reason);
				}

				references << '}';
			}

	#ifdef CCM_BENCH_SUITE
			references << ",\"ccmath_pointer\":{";
			if (rows.size() > begin + 1)
			{
				const auto & baseline = rows[begin + 1].binding;
				references << "\"function\":" << std::quoted(baseline.symbol) << ",\"library\":" << std::quoted(baseline.owner);
			}
			else
			{
				references << "\"unavailable\":\"No matching native entry point\"";
			}
			references << '}';
	#endif

			constexpr std::array labels{
	#ifdef CCM_BENCH_BOOST_SOURCE
				CCM_BENCH_BOOST_SOURCE,
	#else
				"Boost.Math",
	#endif
	#ifdef CCM_BENCH_HAS_GCEM
				CCM_BENCH_GCEM_SOURCE,
	#endif
	#ifndef CCM_BENCH_SUITE
				"CCMath generic",
	#endif
			};

			for (std::size_t i = 0; i < header_variants.size(); ++i)
			{
				const auto & peer = function.headers[i];
				references << ',' << std::quoted(header_variants[i]) << ":{";
				if (peer.kernel)
				{
					NativeBinding source{nullptr, peer.symbol, labels[i], {}};
					references << "\"function\":" << std::quoted(source.symbol) << ",\"library\":" << std::quoted(source.owner);
					const auto * category = std::string_view(header_variants[i]).starts_with("ccmath_") ? "CCMath implementation" : "header library";
					rows.push_back({prefix + header_variants[i], &function, header_variants[i], category, source, nullptr, {}, peer.kernel});
				}
				else
				{
					references << "\"unavailable\":"
							   << std::quoted(*peer.unavailable ? std::string(peer.unavailable)
																: std::string(labels[i]) + " headers unavailable in this build.");
				}

				references << '}';
			}
			references << '}';

			for (auto i = begin; i < rows.size(); ++i)
			{
				rows[i].references = references.str();
			}
#endif

			const auto end{rows.size()};

			for (const auto & profile : function.profiles)
			{
				if (profile.name == "ordinary")
				{
					continue;
				}

				const auto profile_prefix = timing_prefix(function, profile.name);

				for (auto i = begin; i < end; ++i)
				{
					Row row{rows[i]};
					row.name.assign(profile_prefix).append(row.variant);
					row.profile = profile.name;
					row.count	= profile.count;
					rows.push_back(std::move(row));
				}
			}
		}

		return rows;
	}

	std::string prefix(const Function & function, const std::string & workload)
	{
		return std::string(function.precision) + '_' + workload;
	}

	Dataset load(const Function & function, const std::string & workload, std::size_t expected)
	{
		const auto path		  = corpus_directory / (prefix(function, workload) + ".bin");
		const auto bytes	  = fs::file_size(path);
		std::size_t row_bytes = 0;

		for (std::size_t i = 0; i < function.arity; ++i)
		{
			row_bytes += function.inputs[i].wire_bytes;
		}

		if (!bytes || bytes % row_bytes || (expected && bytes / row_bytes != expected))
		{
			throw std::runtime_error("Invalid corpus size: " + path.string());
		}

		const auto count = static_cast<std::size_t>(bytes / row_bytes);
		Dataset dataset{count, {}, {}};
		std::ifstream input(path, std::ios::binary);
		input.exceptions(std::ios::failbit | std::ios::badbit);

		for (std::size_t i = 0; i < function.arity; ++i)
		{
			const auto type = function.inputs[i];
			dataset.inputs.allocate(i, count, type);
			auto * plane = reinterpret_cast<char *>(dataset.inputs.buffers[i].get());
			if (type.native_bytes == type.wire_bytes)
			{
				input.read(plane, static_cast<std::streamsize>(count * type.wire_bytes));
			}
			else
			{
				std::memset(plane, 0, count * type.native_bytes);

				for (std::size_t n = 0; n < count; ++n)
				{
					input.read(plane + n * type.native_bytes, static_cast<std::streamsize>(type.wire_bytes));
				}
			}
		}

		for (std::size_t i = 0; i < function.results; ++i)
		{
			dataset.outputs.allocate(i, count, function.outputs[i]);
		}

		return dataset;
	}

	template <typename Run>
	void run_kernel(const Row & row, Dataset & dataset, Run run)
	{
#ifdef CCM_BENCHMARK_COMPARISONS
		if (row.binding.address)
		{
			NativeBatch native{dataset.inputs.views, row.binding.address};
			run(row.native, &native);
			return;
		}

#endif
		run(row.header ? row.header : row.function->implementation, &dataset.inputs.views);
	}

	void write_platform(std::ostream & stream)
	{
		std::ifstream input(corpus_directory / "platform.json");
		input.exceptions(std::ios::failbit | std::ios::badbit);
		std::string line;
		std::getline(input, line);
		if (line.size() < 2 || line.front() != '{' || line.back() != '}')
		{
			throw std::runtime_error("Invalid campaign platform descriptor");
		}

		ccm::bench::write_environment(stream);
#ifdef CCM_BENCH_SUITE
	#if defined(__aarch64__) || defined(_M_ARM64) || defined(_M_ARM64EC)
		stream << ",\"target_arch\":\"arm64\"";
	#elif defined(__x86_64__) || defined(_M_X64)
		stream << ",\"target_arch\":\"x64\"";
	#endif
	#if defined(__APPLE__) && defined(__x86_64__)
		int translated{};
		std::size_t size = sizeof(translated);
		if (sysctlbyname("sysctl.proc_translated", &translated, &size, nullptr, 0) == 0)
		{
			stream << ",\"rosetta\":" << ccm::bench::json_flag(translated);
		}
	#endif
	#ifdef _LIBCPP_VERSION
		stream << ",\"standard_library\":\"libc++ " << _LIBCPP_VERSION << '"';
	#elif defined(__GLIBCXX__)
		stream << ",\"standard_library\":\"libstdc++ " << _GLIBCXX_RELEASE << " (" << __GLIBCXX__ << ")\"";
	#elif defined(_MSVC_STL_VERSION)
		stream << ",\"standard_library\":\"MSVC STL " << _MSVC_STL_VERSION << " (" << _MSVC_STL_UPDATE << ")\"";
	#else
		stream << ",\"standard_library\":\"Unidentified C++ standard library\"";
	#endif
#endif

#ifdef CCM_BENCHMARK_COMPARISONS
		stream << ",\"comparisons_enabled\":true,\"timing_references\":[";

		for (std::size_t i = 0; i < native_providers.size(); ++i)
		{
			stream << (i == 0 ? "" : ",") << std::quoted(external::name(native_providers[i]));
		}

		for (const auto * variant : header_variants)
		{
			stream << ',' << std::quoted(variant);
		}

	#ifdef CCM_BENCH_SUITE
		stream << ",\"ccmath_pointer\"";
	#endif

		stream << ']';
#else
		stream << ",\"comparisons_enabled\":false,\"timing_references\":[]";
#endif
		stream << ',' << line.substr(1, line.size() - 2);
		write_fp_constants(stream);
	}

	void describe(const std::vector<Row> & rows)
	{
		std::cout << "{\"batch_size\":" << batch_size << ",\"corpus_directory\":" << std::quoted(corpus_directory.string()) << ',';
		write_platform(std::cout);
		std::cout << ",\"cases\":[";
		const char * separator = "";

		for (const auto & row : rows)
		{
			const auto workload = workload_name(*row.function, row.profile);
			const auto path		= corpus_directory / (prefix(*row.function, workload) + ".bin");
			std::cout << separator << "{\"name\":" << std::quoted(ccm::bench::reported_name(row)) << ",\"precision\":" << std::quoted(row.function->precision)
					  << ",\"measurement\":\"" << (row.function->latency ? "latency" : "throughput") << "\",\"batch_size\":" << row.count
					  << ",\"profile\":" << std::quoted(row.profile) << ",\"case_id\":" << std::quoted(row.function->name)
					  << ",\"workload\":" << std::quoted(workload) << ",\"variant\":" << std::quoted(row.variant)
					  << ",\"category\":" << std::quoted(row.category) << ",\"input_file\":" << std::quoted(path.string()) << ',' << row.function->metadata
					  << ",\"references\":" << row.references;
			if (!row.binding.symbol.empty())
			{
				std::cout << ",\"source_symbol\":" << std::quoted(row.binding.symbol) << ",\"source_library\":" << std::quoted(row.binding.owner);
			}
			else if (row.function->source_expression)
			{
				std::cout << ",\"source_expression\":" << row.function->source_expression;
			}

#if defined(CCM_BENCHMARK_COMPARISONS) && defined(CCM_BENCH_SUITE)
			if (row.native)
			{
				const auto & peers = row.function->native;
				const auto adapter = std::find_if(peers.begin(),
												  peers.end(),
												  [&](const NativePeer & peer)
												  {
													  return peer.kernel == row.native;
												  });
				std::cout << ",\"adapter\":" << std::quoted(adapter->adapter);
			}
#endif

			std::cout << '}';
			separator = ",";
		}

		std::cout << "]}\n";
	}

	void write_plane(std::ostream & file, const std::byte * plane, std::size_t count, Type type)
	{
		if (type.native_bytes == type.wire_bytes)
		{
			file.write(reinterpret_cast<const char *>(plane), static_cast<std::streamsize>(count * type.native_bytes));
			return;
		}

		for (std::size_t i = 0; i < count; ++i)
		{
			file.write(reinterpret_cast<const char *>(plane + i * type.native_bytes), static_cast<std::streamsize>(type.wire_bytes));
		}
	}

	std::ofstream create(const fs::path & path)
	{
		std::ofstream output(path, std::ios::binary);
		output.exceptions(std::ios::failbit | std::ios::badbit);
		return output;
	}

	void dump(const fs::path & directory, const std::vector<Row> & rows, bool latency)
	{
		fs::create_directories(directory);
		auto manifest = create(directory / "manifest.json");
		manifest << '{';
		write_platform(manifest);
		manifest << ",\"datasets\":[";
		const char * separator = "";

		for (const auto & function : std::span(functions, function_count))
		{
			if (function.latency != latency)
			{
				continue;
			}

			const auto first = std::find_if(rows.begin(),
											rows.end(),
											[&](const Row & row)
											{
												return row.function == &function;
											});
			if (first == rows.end())
			{
				continue;
			}

			std::vector<Profile> profiles(function.profiles.begin(), function.profiles.end());
#ifndef CCM_BENCH_SUITE
			profiles.insert(profiles.begin() + 1, Profile{"edges", 0});
#endif
			for (const auto & [profile, count] : profiles)
			{
				const bool timed{profile != "edges"};
				const auto workload	  = workload_name(function, profile);
				const auto stem		  = prefix(function, workload);
				auto dataset		  = load(function, workload, count);
				const auto input_name = stem + ".inputs.bin";
				auto inputs			  = create(directory / input_name);

				for (std::size_t i = 0; i < function.arity; ++i)
				{
					write_plane(inputs, dataset.inputs.buffers[i].get(), dataset.count, function.inputs[i]);
				}

				inputs.close();

				manifest << separator << "{\"precision\":" << std::quoted(function.precision) << ",\"workload\":" << std::quoted(workload)
						 << ",\"scope\":" << std::quoted(timed ? "timed" : "edge") << ",\"count\":" << dataset.count << ",\"arity\":" << function.arity
						 << ",\"inputs\":" << std::quoted(input_name) << ',' << function.metadata << ",\"references\":" << first->references
						 << ",\"output_planes\":{";
				std::ostringstream first_planes;
				const char * variant_separator = "";

				for (const auto & row : rows)
				{
					if (row.function != &function || row.profile != (timed ? profile : "ordinary"))
					{
						continue;
					}

					ccm::bench::check_environment();
					run_kernel(row,
							   dataset,
							   [&](auto kernel, const auto * input)
							   {
								   kernel(input, &dataset.outputs.views, dataset.count);
							   });
					ccm::bench::check_environment();

					manifest << variant_separator << std::quoted(row.variant) << ":[";

					for (std::size_t i = 0; i < function.results; ++i)
					{
						const auto suffix	   = i == 0 ? ".outputs.bin" : ".out" + std::to_string(i) + ".bin";
						const auto output_name = stem + '.' + row.variant + suffix;
						auto output			   = create(directory / output_name);
						write_plane(output, dataset.outputs.buffers[i].get(), dataset.count, function.outputs[i]);
						output.close();
						if (i == 0)
						{
							first_planes << variant_separator << std::quoted(row.variant) << ':' << std::quoted(output_name);
						}
						else
						{
							manifest << ',';
						}

						manifest << std::quoted(output_name);
					}

					manifest << ']';
					variant_separator = ",";
				}

				manifest << "},\"outputs\":{" << first_planes.str() << "}}";
				separator = ",";
			}
		}

		manifest << "]}\n";
		manifest.close();
	}

	void measure(benchmark::State & state, const Row & row)
	{
		auto dataset = load(*row.function, workload_name(*row.function, row.profile), row.count);
		ccm::bench::check_environment();
		run_kernel(row,
				   dataset,
				   [&](auto kernel, const auto * input)
				   {
					   ccm::bench::measure_batch(state, kernel, dataset.count, &dataset.outputs.views, input);
				   });
		ccm::bench::check_environment();
	}

	void register_row(const Row & row)
	{
		benchmark::RegisterBenchmark(row.name.c_str(), measure, row)->UseRealTime()->Unit(benchmark::kNanosecond);
	}
} // namespace

int main(int argc, char ** argv)
{
	try
	{
		ccm::bench::check_environment();
		const auto rows = timing_rows();
		if (argc == 2 && std::string(argv[1]) == "--describe")
		{
			describe(rows);
			return 0;
		}

		if (argc == 3 && (std::string_view{argv[1]} == "--dump" || std::string_view{argv[1]} == "--dump-latency"))
		{
			std::vector<Row> selected;
			ccm::bench::register_in_campaign_order(rows,
												   [&](const Row & row)
												   {
													   selected.push_back(row);
												   });
			dump(argv[2], selected, std::string_view{argv[1]} == "--dump-latency");
			return 0;
		}

		benchmark::Initialize(&argc, argv);
		if (benchmark::ReportUnrecognizedArguments(argc, argv))
		{
			return 1;
		}

		ccm::bench::add_environment_context();
		ccm::bench::register_in_campaign_order(rows, register_row);

		const auto matched = benchmark::RunSpecifiedBenchmarks();
		benchmark::Shutdown();
		return matched == 0 ? 1 : 0;
	}
	catch (const std::exception & error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}

#include "corpus.hpp"
#include "kernels/kernels.hpp"
#include "shared/benchmark_environment.hpp"
#include "shared/campaign_order.hpp"

#include <benchmark/benchmark.h>
#ifdef CCM_BENCHMARK_COMPARISONS
	#include "kernels/mpfr.hpp"
	#include "shared/external_libm.hpp"

	#include <mpfr.h>
#endif

#include <functional>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

namespace ccm::bench::power
{
	struct Measurement
	{
		std::string name;
		std::string_view precision;
		std::string_view workload;
		const char * variant;
		const char * category;
		std::string_view source_library;
		std::string_view source_symbol;
		std::function<void(benchmark::State &)> run;
	};

	template <typename T, typename Kernel, typename... Inputs>
	void run_batch(const Corpus<T> & corpus, benchmark::State * state, Kernel kernel, const Inputs *... inputs)
	{
		if (state)
		{
			measure_batch(*state, kernel, corpus.count, corpus.out.get(), inputs...);
		}
		else
		{
			kernel(inputs..., corpus.out.get(), corpus.padded);
		}
	}

#ifdef CCM_BENCHMARK_COMPARISONS
	template <typename T>
	struct ExternalPow
	{
		using Scalar = T (*)(T, T);
		const char * name;
		external::Symbol<Scalar> symbol;

		explicit ExternalPow(external::Provider provider)
			: name(external::name(provider)),
			  symbol(external::library(provider).resolve<Scalar>(std::is_same_v<T, float> ? "powf" : "pow"))
		{}

		struct Inputs
		{
			Scalar function;
			const T * bases;
			const T * exponents;
		};

		template <unsigned Power>
		static void batch(const Inputs * inputs, T * output, std::size_t count)
		{
			const auto function = inputs->function;
			for (std::size_t i = 0; i < count; ++i)
			{
				const T y = Power == 0 ? inputs->exponents[i] : static_cast<T>(Power);
				output[i] = function(inputs->bases[i], y);
			}
		}

		void evaluate(const Corpus<T> & corpus, benchmark::State * state) const
		{
			const Inputs inputs{symbol.function, corpus.x.get(), corpus.y.get()};
			run_batch(corpus, state, corpus.select(batch<0>, batch<3>, batch<7>), &inputs);
		}
	};
#endif

	template <typename T>
	struct Experiment
	{
		std::vector<Kernel<T>> methods	= kernels<T>();
		std::vector<Corpus<T>> datasets = load_corpora<T>();
#ifdef CCM_BENCHMARK_COMPARISONS
		std::array<ExternalPow<T>, 2> providers{ExternalPow<T>{external::Provider::aocl}, ExternalPow<T>{external::Provider::openlibm}};
#endif

		template <typename Visitor>
		void visit_batches(const Corpus<T> & corpus, Visitor visit) const
		{
#ifdef CCM_BENCHMARK_COMPARISONS
			static const std::string mpfr_source = std::string{"MPFR "} + mpfr_get_version();
			visit("mpfr",
				  "MPFR at native precision, round-to-nearest",
				  mpfr_source,
				  corpus.select("mpfr_pow", "mpfr_pow_ui", "mpfr_pow_ui"),
				  [&corpus](benchmark::State * state)
				  {
					  mpfr_batch::evaluate(corpus, state);
				  });
#endif
			for (const auto & method : methods)
			{
				if (const auto kernel = corpus.select(method.runtime, method.cube, method.seventh))
				{
					std::string_view source, symbol;
#ifdef CCM_BENCH_BOOST_SOURCE
					if (std::string_view{method.name} == "boost_math")
					{
						source = CCM_BENCH_BOOST_SOURCE;
						symbol = corpus.select("", "boost::math::pow<3>", "boost::math::pow<7>");
					}
#endif
#ifdef CCM_BENCH_GCEM_SOURCE
					if (std::string_view{method.name} == "gcem" || std::string_view{method.name} == "gcem_integer")
					{
						source = CCM_BENCH_GCEM_SOURCE;
						symbol = "gcem::pow";
					}
#endif
					visit(method.name,
						  method.category,
						  source,
						  symbol,
						  [&corpus, kernel](benchmark::State * state)
						  {
							  run_batch(corpus, state, kernel, corpus.x.get(), corpus.y.get());
						  });
				}
			}
#ifdef CCM_BENCHMARK_COMPARISONS
			for (const auto & provider : providers)
			{
				if (provider.symbol.function)
				{
					visit(provider.name,
						  "external scalar libm",
						  provider.symbol.owner,
						  provider.symbol.symbol,
						  [&corpus, &provider](benchmark::State * state)
						  {
							  provider.evaluate(corpus, state);
						  });
				}
			}
#endif
		}

		void append_cases(std::vector<Measurement> & cases) const
		{
			for (const auto & corpus : datasets)
			{
				if (!corpus.timed())
				{
					continue;
				}

				const auto add = [&](const char * variant, const char * category, std::string_view owner, std::string_view symbol, auto evaluate)
				{
					auto name = "pow/" + std::string{precision<T>} + "/" + corpus.profile + "/" + variant;
					auto run  = [evaluate](benchmark::State & state)
					{
						check_environment();
						evaluate(&state);
						check_environment();
					};
					cases.push_back({std::move(name), precision<T>, corpus.profile, variant, category, owner, symbol, std::move(run)});
				};
				visit_batches(corpus, add);
			}
		}

		void describe_unavailable(std::ostream & output, const char *& separator) const
		{
			for (const auto & method : methods)
			{
				if (method.unavailable)
				{
					output << std::exchange(separator, ",") << "{\"precision\":" << std::quoted(precision<T>) << ",\"variant\":" << std::quoted(method.name)
						   << ",\"reason\":" << std::quoted(method.unavailable) << "}";
				}
			}
#ifdef CCM_BENCHMARK_COMPARISONS
			for (const auto & provider : providers)
			{
				if (!provider.symbol.function)
				{
					output << std::exchange(separator, ",") << "{\"precision\":" << std::quoted(precision<T>) << ",\"variant\":" << std::quoted(provider.name)
						   << ",\"reason\":" << std::quoted(provider.symbol.unavailable) << "}";
				}
			}
			for (const auto & corpus : datasets)
			{
				if (corpus.timed() && corpus.select(true, false, false))
				{
					output << std::exchange(separator, ",") << "{\"precision\":" << std::quoted(precision<T>) << ",\"workload\":" << std::quoted(corpus.profile)
						   << ",\"variant\":\"boost_math\",\"reason\":\"Boost.Math pow requires a compile-time integer exponent\"}";
				}
			}
#endif
		}

		void dump(const std::filesystem::path & directory, std::ostream & manifest, const char *& separator) const
		{
			for (const auto & corpus : datasets)
			{
				const auto stem		   = std::string{precision<T>} + "_" + corpus.profile;
				const auto inputs_name = stem + ".inputs.bin";
				std::ofstream inputs{directory / inputs_name, std::ios::binary};
				inputs.exceptions(std::ios::badbit | std::ios::failbit);
				write_words(inputs, corpus.x.get(), corpus.count);
				write_words(inputs, corpus.y.get(), corpus.count);
				inputs.close();

				manifest << std::exchange(separator, ",") << "{\"precision\":" << std::quoted(precision<T>) << ",\"workload\":" << std::quoted(corpus.profile)
						 << ",\"scope\":" << std::quoted(corpus.timed() ? "timed" : "edge") << ",\"count\":" << corpus.count
						 << ",\"inputs\":" << std::quoted(inputs_name);
				if (corpus.profile == "accuracy_edges")
				{
					const auto categories = stem + ".categories.txt";
					std::filesystem::copy_file(corpus_directory / categories, directory / categories);
					manifest << ",\"categories\":" << std::quoted(categories);
				}

				manifest << ",\"outputs\":{";
				const char * output_separator = "";
				const auto write_output		  = [&](const char * variant, const char *, std::string_view, std::string_view, auto evaluate)
				{
					check_environment();
					evaluate(nullptr);
					check_environment();
					const auto output_name = stem + "." + variant + ".outputs.bin";
					std::ofstream output{directory / output_name, std::ios::binary};
					output.exceptions(std::ios::badbit | std::ios::failbit);
					write_words(output, corpus.out.get(), corpus.count);
					output.close();
					manifest << std::exchange(output_separator, ",") << std::quoted(variant) << ":" << std::quoted(output_name);
				};
				visit_batches(corpus, write_output);

				manifest << "}}";
			}
		}
	};

	std::string registration_name(const Measurement & row)
	{
#ifdef CODSPEED_ENABLED
		return CUR_FILE + row.name;
#else
		return row.name;
#endif
	}

	std::string reported_name(const Measurement & row)
	{
#ifdef CODSPEED_ENABLED
		return registration_name(row);
#else
		return row.name + "/real_time";
#endif
	}

	void describe(const std::vector<Measurement> & cases, const Experiment<float> & single, const Experiment<double> & dual)
	{
		std::cout << "{\"batch_size\":" << batch_size << ",\"corpus_directory\":" << std::quoted(corpus_directory.string()) << ",";
		write_environment(std::cout);
#ifdef CCM_BENCHMARK_COMPARISONS
		std::cout << ",\"comparisons_enabled\":true,\"timing_references\":[\"mpfr\",\"amd_libm\",\"openlibm\",\"boost_math\",\"gcem\"]"
				  << ",\"mpfr_version\":" << std::quoted(mpfr_get_version());
#else
		std::cout << ",\"comparisons_enabled\":false,\"timing_references\":[]";
#endif
		std::cout << ",\"cases\":[";
		const char * separator = "";
		for (const auto & row : cases)
		{
			std::cout << std::exchange(separator, ",") << "{\"name\":" << std::quoted(reported_name(row)) << ",\"precision\":" << std::quoted(row.precision)
					  << ",\"workload\":" << std::quoted(row.workload) << ",\"variant\":" << std::quoted(row.variant)
					  << ",\"category\":" << std::quoted(row.category);
			if (!row.source_library.empty())
			{
				std::cout << ",\"source_library\":" << std::quoted(row.source_library) << ",\"source_symbol\":" << std::quoted(row.source_symbol);
			}
			std::cout << "}";
		}

		std::cout << "],\"unavailable\":[";
		separator = "";
		single.describe_unavailable(std::cout, separator);
		dual.describe_unavailable(std::cout, separator);
		std::cout << "]}\n";
	}

	void dump(const std::filesystem::path & directory, const Experiment<float> & single, const Experiment<double> & dual)
	{
		if (!std::filesystem::create_directories(directory))
		{
			throw std::runtime_error("dump requires a new directory: " + directory.string());
		}

		std::ostringstream manifest;
		manifest << "{";
		write_environment(manifest);
		manifest << ",\"datasets\":[";
		const char * separator = "";
		single.dump(directory, manifest, separator);
		dual.dump(directory, manifest, separator);
		manifest << "]}\n";

		const auto temporary = directory / "manifest.partial";
		std::ofstream output{temporary};
		output.exceptions(std::ios::badbit | std::ios::failbit);
		output << manifest.str();
		output.close();
		std::filesystem::rename(temporary, directory / "manifest.json");
	}

	int run(int argc, char ** argv)
	{
		const Experiment<float> single;
		const Experiment<double> dual;
		std::vector<Measurement> cases;
		single.append_cases(cases);
		dual.append_cases(cases);
		if (argc == 2 && std::string_view{argv[1]} == "--describe")
		{
			describe(cases, single, dual);
			return 0;
		}

		check_environment();
		if (argc == 3 && std::string_view{argv[1]} == "--dump")
		{
			dump(argv[2], single, dual);
			return 0;
		}

		benchmark::Initialize(&argc, argv);
		if (benchmark::ReportUnrecognizedArguments(argc, argv))
		{
			return 1;
		}

		add_environment_context();
		register_in_campaign_order(cases,
								   [](const auto & row)
								   {
									   benchmark::RegisterBenchmark(registration_name(row), row.run)->UseRealTime()->Unit(benchmark::kNanosecond);
								   });
		const auto matched = benchmark::RunSpecifiedBenchmarks();
		benchmark::Shutdown();
		return matched == 0 ? 1 : 0;
	}
} // namespace ccm::bench::power

int main(int argc, char ** argv)
{
	try
	{
		return ccm::bench::power::run(argc, argv);
	}
	catch (const std::exception & error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}

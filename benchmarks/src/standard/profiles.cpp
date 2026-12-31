#include "shared/benchmark_environment.hpp"
#include "shared/external_libm.hpp"

#include <benchmark/benchmark.h>

#include <ccmath/__internal/predef/attributes/never_inline.hpp>
#include <ccmath/ccmath.hpp>

#include <algorithm>
#include <bit>
#include <cfenv>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <vector>

using Unary	 = double (*)(double);
using Binary = double (*)(double, double);

template <typename Kernel>
struct Implementation
{
	const char * name;
	Kernel invoke;
};

template <typename Kernel>
using Runners = std::vector<Implementation<Kernel>>;

struct Pair
{
	double x, y;
};

static_assert(sizeof(Pair) == 16 && std::endian::native == std::endian::little);
static_assert(ccm::_internal::rt::has_native_fma<double>);

template <typename Kernel>
static Runners<Kernel> implementations(const char * operation, Kernel generic)
{
	using ccm::bench::external::library;
	using ccm::bench::external::Provider;

#ifdef __x86_64__
	constexpr auto provider		= Provider::aocl;
	constexpr auto architecture = "x86_64";
	constexpr auto vendor		= "amd";
#elif defined(__aarch64__)
	constexpr auto provider		= Provider::arm_libm;
	constexpr auto architecture = "aarch64";
	constexpr auto vendor		= "arm";
#endif

	const auto gnu	= library(Provider::glibc_libm).template resolve<Kernel>(operation);
	const auto llvm = library(Provider::llvm_libc).template resolve<Kernel>(operation);
	if (!gnu.function || !llvm.function)
	{
		throw std::runtime_error(!gnu.function ? gnu.unavailable : llvm.unavailable);
	}

	const auto binding = library(provider).template resolve<Kernel>(operation);
	if (!binding.function && std::string_view{operation} == "pow")
	{
		throw std::runtime_error(binding.unavailable);
	}

	ccm::bench::check_environment();
	std::cerr << "architecture=" << architecture << " operation=" << operation << " compiler=" << CCM_BENCH_COMPILER
			  << " nearest-even gradual-underflow vendor=" << (binding.function ? vendor : "none") << " symbol=" << binding.symbol
			  << " library=" << binding.owner << " glibc_libm=" << gnu.owner << " llvm_libc=" << llvm.owner << '\n';

	Runners<Kernel> runners{{"ccmath", generic}, {"glibc_libm", gnu.function}, {"llvm_libc", llvm.function}};
	if (binding.function)
	{
		runners.push_back({vendor, binding.function});
	}

	return runners;
}

static std::vector<Pair> read_pairs(const std::filesystem::path & path)
{
	const auto bytes = std::filesystem::file_size(path);
	if (bytes == 0 || bytes % sizeof(Pair) != 0)
	{
		throw std::runtime_error("Invalid corpus size for " + path.string());
	}

	std::ifstream input(path, std::ios::binary);
	input.exceptions(std::ios::failbit | std::ios::badbit);
	std::vector<Pair> pairs(bytes / sizeof(Pair));
	input.read(reinterpret_cast<char *>(pairs.data()), static_cast<std::streamsize>(bytes));

	return pairs;
}

static std::uint64_t fingerprint(double value)
{
	auto bits = std::bit_cast<std::uint64_t>(value);
	bits ^= bits >> 30;
	bits *= 0xbf58476d1ce4e5b9ULL;
	bits ^= bits >> 27;
	bits *= 0x94d049bb133111ebULL;

	return bits ^ (bits >> 31);
}

template <typename Kernel>
static void check(const Runners<Kernel> & runners)
{
	std::cout << "file,kernel,count,checksum\n";
	bool found = false;

	for (const auto & entry : std::filesystem::directory_iterator("corpus"))
	{
		const auto & path = entry.path();
		if (path.extension() != ".pairs")
		{
			continue;
		}

		const auto pairs = read_pairs(path);
		found			 = true;

		for (auto [name, invoke] : runners)
		{
			std::uint64_t checksum = 0;

			for (auto [x, y] : pairs)
			{
				if constexpr (std::is_same_v<Kernel, Unary>)
				{
					checksum += fingerprint(invoke(x));
				}
				else
				{
					checksum += fingerprint(invoke(x, y));
				}
			}

			std::cout << path.stem().string() << ',' << name << ',' << pairs.size() << ',' << checksum << '\n';
		}
	}

	if (!found)
	{
		throw std::runtime_error("No corpus files");
	}
}

template <typename Kernel>
CCM_NEVER_INLINE static std::int64_t elapsed_ns(Kernel invoke, const Pair * pairs, double * output, std::size_t count)
{
	const auto start = std::chrono::steady_clock::now();

	for (std::size_t i = 0; i < count; ++i)
	{
		if constexpr (std::is_same_v<Kernel, Unary>)
		{
			output[i] = invoke(pairs[i].x);
		}
		else
		{
			output[i] = invoke(pairs[i].x, pairs[i].y);
		}
	}

	benchmark::ClobberMemory();

	return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
}

template <typename Kernel>
static void measure(const Runners<Kernel> & runners, std::string_view operation, int block, const std::string & profile, const std::string & file,
					unsigned seed, std::span<const unsigned> order)
{
	constexpr std::size_t minimum_calls = 262144;
	auto corpus							= read_pairs("corpus/" + file + ".pairs");
	const auto repeats					= (minimum_calls + corpus.size() - 1) / corpus.size();
	std::mt19937 rng(seed);
	std::vector<Pair> pairs;
	pairs.reserve(repeats * corpus.size());
	const auto append_group = [&](std::span<Pair> group)
	{
		for (std::size_t i = 0; i < repeats; ++i)
		{
			std::shuffle(group.begin(), group.end(), rng);
			pairs.insert(pairs.end(), group.begin(), group.end());
		}
	};

	if (profile == "grouped" && operation != "pow")
	{
		if (corpus.size() != 20000)
		{
			throw std::runtime_error("Expected 20000 grouped controls");
		}

		std::span controls{corpus};
		append_group(controls.first(10000));
		append_group(controls.subspan(10000, 5000));
		append_group(controls.last(5000));
	}
	else
	{
		append_group(corpus);
	}

	if (profile == "grouped" && operation == "pow")
	{
		const auto halves = std::partition(pairs.begin(),
										   pairs.end(),
										   [](Pair p)
										   {
											   return p.y != 0.5;
										   });

		std::partition(pairs.begin(),
					   halves,
					   [](Pair p)
					   {
						   return p.y != 2.0;
					   });
	}

	std::uint64_t stream = 0;

	for (auto [x, y] : pairs)
	{
		stream = (stream ^ fingerprint(x)) * 1099511628211ULL;
		stream = (stream ^ fingerprint(y)) * 1099511628211ULL;
	}

	std::vector<double> output(pairs.size());

	for (std::size_t pos = 0; pos < order.size(); ++pos)
	{
		const auto [name, invoke] = runners[order[pos]];
		elapsed_ns(invoke, pairs.data(), output.data(), pairs.size());
		std::feclearexcept(FE_ALL_EXCEPT);
		const auto elapsed = elapsed_ns(invoke, pairs.data(), output.data(), pairs.size());

		std::uint64_t checksum = 0;

		for (double v : output)
		{
			checksum += fingerprint(v);
		}

		std::cout << block << ',' << profile << ',' << file << ',' << pos << ',' << name << ',' << pairs.size() << ',' << repeats << ',' << elapsed << ','
				  << stream << ',' << checksum << '\n';
	}
}

template <typename Kernel>
static void run_block(const Runners<Kernel> & runners, std::string_view operation, int target)
{
	std::vector<unsigned> indices(runners.size());
	std::iota(indices.begin(), indices.end(), 0U);
	std::string line;

	while (std::getline(std::cin, line))
	{
		std::istringstream plan(line);
		int block, dataset;
		if (!(plan >> block >> dataset) || block != target)
		{
			continue;
		}

		std::cout << "block,profile,file,position,kernel,calls,repeats,elapsed_ns,input_hash,output_hash\n";

		do
		{
			std::string profile, file;
			unsigned seed;
			std::vector<unsigned> order(runners.size());
			plan >> profile >> file >> seed;

			for (auto & index : order)
			{
				plan >> index;
			}

			if (!plan || file.find('/') != std::string::npos || !std::ranges::is_permutation(order, indices))
			{
				throw std::runtime_error("Invalid benchmark schedule in block " + std::to_string(block));
			}

			measure(runners, operation, block, profile, file, seed, order);
		} while (plan >> std::ws && !plan.eof());

		return;
	}

	throw std::runtime_error("Missing benchmark block");
}

template <typename Kernel>
static int run(const char * operation, std::string_view argument, Kernel generic)
{
	const auto runners = implementations(operation, generic);
	if (argument == "--check")
	{
		check(runners);
		return 0;
	}

	int target;
	const auto [end, error] = std::from_chars(argument.begin(), argument.end(), target);
	if (error != std::errc{} || end != argument.end() || target < 0)
	{
		throw std::runtime_error("Invalid benchmark block number");
	}

	run_block(runners, operation, target);
	return 0;
}

int main(int argc, char ** argv)
{
	try
	{
		if (argc != 3)
		{
			throw std::runtime_error("Expected an operation followed by --check or a block number");
		}

		const std::string_view operation{argv[1]}, argument{argv[2]};
#include "profile_calls.inc"

		throw std::runtime_error("Unknown scalar operation " + std::string(operation));
	}
	catch (const std::exception & error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}

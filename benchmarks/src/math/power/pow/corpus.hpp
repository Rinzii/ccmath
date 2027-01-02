#pragma once

#include "shared/batch.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ccm::bench::power
{
	inline constexpr std::size_t batch_size = 4096;
	inline const std::filesystem::path corpus_directory{CCM_POW_CORPUS_DIRECTORY};

	template <typename T>
	struct Corpus
	{
		std::string profile;
		std::size_t count;
		std::size_t padded;
		std::unique_ptr<T[], BatchDeleter> x, y, out;

		Corpus(std::string name, std::size_t size)
			: profile{std::move(name)},
			  count{size},
			  padded{(count + 15) / 16 * 16},
			  x{make_batch_buffer<T>(padded)},
			  y{make_batch_buffer<T>(padded)},
			  out{make_batch_buffer<T>(padded)}
		{
			std::fill_n(x.get() + count, padded - count, static_cast<T>(1));
			std::fill_n(y.get() + count, padded - count, static_cast<T>(1));
			std::fill_n(out.get(), padded, static_cast<T>(0));
		}

		bool timed() const
		{
			return !profile.ends_with("edges");
		}

		template <typename Function>
		Function select(Function runtime, Function cube, Function seventh) const
		{
			if (profile.starts_with("fixed_3"))
			{
				return cube;
			}

			if (profile.starts_with("fixed_7"))
			{
				return seventh;
			}

			return runtime;
		}
	};

	template <typename T>
	inline constexpr std::string_view precision = std::is_same_v<T, float> ? "f32" : "f64";

	template <typename T>
	using Word = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;

	template <typename T>
	T little_endian(T value)
	{
		if constexpr (std::endian::native == std::endian::big)
		{
			auto bytes = std::bit_cast<std::array<char, sizeof(T)>>(value);
			std::reverse(bytes.begin(), bytes.end());
			return std::bit_cast<T>(bytes);
		}

		return value;
	}

	template <typename T>
	Corpus<T> read_corpus(const char * profile)
	{
		static_assert(std::numeric_limits<T>::is_iec559 && (sizeof(T) == 4 || sizeof(T) == 8));
		const auto file	 = corpus_directory / (std::string{precision<T>} + "_" + profile + ".bin");
		const auto bytes = std::filesystem::file_size(file);
		const auto count = bytes / (2 * sizeof(T));
		if (bytes == 0 || bytes % (2 * sizeof(T)) != 0 || count > std::numeric_limits<std::size_t>::max() - 15 ||
			(std::string_view{profile} != "accuracy_edges" && count != batch_size))
		{
			throw std::runtime_error("invalid corpus size: " + file.string());
		}

		Corpus<T> corpus{profile, static_cast<std::size_t>(count)};
		std::ifstream input{file, std::ios::binary};
		input.exceptions(std::ios::badbit | std::ios::failbit);

		for (auto * axis : {corpus.x.get(), corpus.y.get()})
		{
			input.read(reinterpret_cast<char *>(axis), static_cast<std::streamsize>(count * sizeof(T)));
			if constexpr (std::endian::native == std::endian::big)
			{
				std::transform(axis, axis + count, axis, little_endian<T>);
			}
		}

		return corpus;
	}

	template <typename T>
	Corpus<T> fixed_edges(const Corpus<T> & edges, int exponent)
	{
		std::set<Word<T>> seen;
		std::vector<T> bases;

		for (std::size_t i = 0; i < edges.count; ++i)
		{
			if (seen.insert(std::bit_cast<Word<T>>(edges.x[i])).second)
			{
				bases.push_back(edges.x[i]);
			}
		}

		Corpus<T> corpus{"fixed_" + std::to_string(exponent) + "_edges", bases.size()};
		std::copy(bases.begin(), bases.end(), corpus.x.get());
		std::fill_n(corpus.y.get(), corpus.padded, static_cast<T>(exponent));
		return corpus;
	}

	template <typename T>
	std::vector<Corpus<T>> load_corpora()
	{
		std::vector<Corpus<T>> corpora;

		for (const auto * profile : {"ordinary", "large_exponents", "wide_range", "integer_exponents", "fixed_3", "fixed_7", "accuracy_edges"})
		{
			corpora.push_back(read_corpus<T>(profile));
		}

		const auto edge_index = corpora.size() - 1;

		for (const int exponent : {3, 7})
		{
			corpora.push_back(fixed_edges(corpora[edge_index], exponent));
		}

		return corpora;
	}

	template <typename T>
	void write_words(std::ostream & output, const T * values, std::size_t count)
	{
		if constexpr (std::endian::native == std::endian::little)
		{
			output.write(reinterpret_cast<const char *>(values), static_cast<std::streamsize>(count * sizeof(T)));
		}
		else
		{
			for (std::size_t i = 0; i < count; ++i)
			{
				const auto word = little_endian(values[i]);
				output.write(reinterpret_cast<const char *>(&word), sizeof(word));
			}
		}
	}
} // namespace ccm::bench::power

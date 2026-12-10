#pragma once

#include "kernels.hpp"
#include "shared/mpfr.hpp"

#include <limits>
#include <vector>

namespace ccm::bench::standard
{
	struct MpfrBatch
	{
		template <typename T>
		void import(std::size_t index, std::size_t count)
		{
			const auto * values = static_cast<const T *>(native[index]);
			auto & plane		= operands[index];
			plane.reserve(count);
			for (std::size_t i = 0; i < count; ++i)
			{
				auto & value = plane.emplace_back(std::numeric_limits<T>::digits);
				set_mpfr(value.get(), values[i]);
			}
		}

		Planes native;
		mpfr_exp_t minimum, maximum;
		mutable MpfrValue value, integral;
		std::array<std::vector<MpfrValue>, 6> operands;
	};

	template <typename Target, typename... Inputs>
	MpfrBatch prepare_mpfr(const Planes & native, std::size_t count)
	{
		using Limits			= std::numeric_limits<Target>;
		constexpr bool floating = std::is_floating_point_v<Target>;
		MpfrBatch prepared{native,
						   floating ? Limits::min_exponent - Limits::digits + 1 : mpfr_get_emin(),
						   floating ? Limits::max_exponent : mpfr_get_emax(),
						   MpfrValue(Limits::digits),
						   MpfrValue(Limits::digits),
						   {}};
		std::size_t index = 0;
		(prepared.import<Inputs>(index++, count), ...);
		return prepared;
	}
} // namespace ccm::bench::standard

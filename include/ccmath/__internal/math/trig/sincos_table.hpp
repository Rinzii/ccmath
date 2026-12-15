#pragma once

#include "../../predef/optimization.hpp" // IWYU pragma: keep

namespace ccm::_internal
{
	template <typename T>
	struct SinCosTable
	{
#ifdef CCM_MATH_HAS_SMALL_TABLES
		T values[5];

		constexpr SinCosTable(T first, T second, T third, T peak) noexcept : values{T{0}, first, second, third, peak} {}

		[[nodiscard]] constexpr T operator[](unsigned k) const noexcept
		{
			const unsigned phase = k & 7U;
			const T value		 = values[phase > 4 ? 8 - phase : phase];
			return (k & 8U) != 0 && value != T{0} ? -value : value;
		}
#else

		T values[16];

		constexpr SinCosTable(T first, T second, T third, T peak) noexcept
			: values{
				  T{0}, first, second, third, peak, third, second, first, T{0}, -first, -second, -third, peak == T{0} ? peak : -peak, -third, -second, -first}
		{}

		[[nodiscard]] constexpr T operator[](unsigned k) const noexcept
		{
			return values[k & 15U];
		}
#endif
	};
} // namespace ccm::_internal

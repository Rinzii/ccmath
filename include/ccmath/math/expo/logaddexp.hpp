#pragma once

#include "../../__internal/support/cmath_result.hpp"
#include "__logaddexp/kernel.hpp"

#include <type_traits>

namespace ccm
{
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, bool> = true>
	constexpr T logaddexp(T x, T y) noexcept
	{
		return _internal::gen::logaddexp_gen(x, y);
	}

	template <typename Arithmetic1, typename Arithmetic2>
	constexpr auto logaddexp(Arithmetic1 x, Arithmetic2 y) noexcept -> _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>
	{
		using shared_type = _internal::support::cmath_result_t<Arithmetic1, Arithmetic2>;
		return ccm::logaddexp(_internal::support::cmath_promote<shared_type>(x), _internal::support::cmath_promote<shared_type>(y));
	}
} // namespace ccm

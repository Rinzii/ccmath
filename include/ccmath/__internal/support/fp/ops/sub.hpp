
#pragma once

#include "ccmath/__internal/support/fp/ops/add_or_sub.hpp"

#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::support::fp::op
{

	template <typename OutType, typename InType>
	constexpr std::enable_if_t<std::is_floating_point_v<OutType> && std::is_floating_point_v<InType> && sizeof(OutType) <= sizeof(InType), OutType>
	sub(InType x, InType y)
	{
		return add_or_sub</*IsSub=*/true, OutType>(x, y);
	}

} // namespace ccm::_internal::support::fp::op

/// \endcond


#pragma once

#include "../../../config/abi.hpp"
#include "../../../cpp/type_traits.hpp"
#include "../../type_traits.hpp"
#include "add_or_sub.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace support::fp::op
	{
		template <typename OutType, typename InType>
		constexpr cpp::enable_if_t<traits::is_fp_no_wider_v<OutType, InType>, OutType> add(InType x, InType y)
		{
			return add_or_sub</*IsSub=*/false, OutType>(x, y);
		}
	} // namespace support::fp::op

CCM_END_INTERNAL_NAMESPACE

/// \endcond

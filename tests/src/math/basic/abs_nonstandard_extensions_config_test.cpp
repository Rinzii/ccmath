/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <ccmath/__internal/config/type_support.hpp>
#include <ccmath/__internal/types/int128_types.hpp>
#include <ccmath/math/basic/fabs.hpp>

#include <limits>
#include <type_traits>

namespace
{

	static_assert(std::is_same_v<decltype(ccm::abs(0U)), unsigned int>);
	static_assert(std::is_same_v<decltype(ccm::abs(0UL)), unsigned long>);
	static_assert(std::is_same_v<decltype(ccm::abs(0ULL)), unsigned long long>);
	static_assert(ccm::abs(5U) == 5U);
	static_assert(ccm::abs(std::numeric_limits<unsigned int>::max()) == std::numeric_limits<unsigned int>::max());
	static_assert(ccm::abs(std::numeric_limits<unsigned long>::max()) == std::numeric_limits<unsigned long>::max());
	static_assert(ccm::abs(std::numeric_limits<unsigned long long>::max()) == std::numeric_limits<unsigned long long>::max());

	// The extensions only accept calls the standard rejects. Every standard call keeps its meaning.
	static_assert(std::is_same_v<decltype(ccm::abs(0)), int>);
	static_assert(std::is_same_v<decltype(ccm::abs(0L)), long>);
	static_assert(std::is_same_v<decltype(ccm::abs(0LL)), long long>);
	static_assert(std::is_same_v<decltype(ccm::abs(static_cast<short>(0))), int>);
	static_assert(std::is_same_v<decltype(ccm::abs(static_cast<unsigned char>(0))), int>);
	static_assert(std::is_same_v<decltype(ccm::abs(false)), int>);
	static_assert(std::is_same_v<decltype(ccm::abs(0.0F)), float>);
	static_assert(ccm::abs(std::numeric_limits<short>::min()) == -static_cast<int>(std::numeric_limits<short>::min()));
	static_assert(ccm::abs(-2.5) == 2.5);

#ifdef CCM_TYPES_HAS_INT128
	using ccm::_internal::types::int128_t;
	using ccm::_internal::types::uint128_t;

	static_assert(std::is_same_v<decltype(ccm::abs(static_cast<int128_t>(0))), int128_t>);
	static_assert(std::is_same_v<decltype(ccm::abs(static_cast<uint128_t>(0))), uint128_t>);
	static_assert(ccm::abs(-(static_cast<int128_t>(1) << 100)) == (static_cast<int128_t>(1) << 100));
	static_assert(ccm::abs(static_cast<int128_t>(1) << 100) == (static_cast<int128_t>(1) << 100));
	static_assert(ccm::abs(~static_cast<uint128_t>(0)) == ~static_cast<uint128_t>(0));
#endif

} // namespace

int main()
{
	return 0;
}

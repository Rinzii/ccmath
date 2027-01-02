// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include <ccmath/__internal/config/arch/cpu_features.hpp>
#if defined(CCMATH_RUNTIME_X86) || defined(CCMATH_RUNTIME_ARM64)
const ccm::_internal::CpuFeatures & from_second_unit() noexcept
{
	return ccm::_internal::cpu_features();
}
#endif

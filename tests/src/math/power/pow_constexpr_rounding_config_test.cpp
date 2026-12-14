#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/power/pow.hpp"

#include <cfenv>
#include <limits>

int main()
{
	constexpr bool upward	= CCM_CONSTEXPR_ROUNDING_MODE == FE_UPWARD;
	constexpr bool downward = CCM_CONSTEXPR_ROUNDING_MODE == FE_DOWNWARD;

	static_assert(ccm::pow(1.1, 3.0) == (upward ? 0x1.54bc6a7ef9db4p+0 : 0x1.54bc6a7ef9db3p+0));
	static_assert(ccm::pow(1.2, 3.0) == (upward ? 0x1.ba5e353f7ced9p+0 : 0x1.ba5e353f7ced8p+0));
	static_assert(ccm::pow(1.5, -2.0) == (upward ? 0x1.c71c71c71c71dp-2 : 0x1.c71c71c71c71cp-2));
	static_assert(ccm::pow(-1.5, -3.0) == (downward ? -0x1.2f684bda12f69p-2 : -0x1.2f684bda12f68p-2));
	static_assert(ccm::pow(0.7, 1.5) == (upward ? 0x1.2bdbe460916e1p-1 : 0x1.2bdbe460916e0p-1));
	static_assert(ccm::pow(2.0, 0.5) == (upward ? 0x1.6a09e667f3bcdp+0 : 0x1.6a09e667f3bccp+0));
	static_assert(ccm::pow(2.0, -0.5) == (upward ? 0x1.6a09e667f3bcdp-1 : 0x1.6a09e667f3bccp-1));
	static_assert(ccm::pow(0x1.8p-1073, -0.5) == (upward ? 0x1.279a74590331dp+536 : 0x1.279a74590331cp+536));
	static_assert(ccm::pow(0x1p-1074, 0.5) == 0x1p-537);
	static_assert(ccm::pow(1.1, 0.1) == (upward ? 0x1.02739c65d58c0p+0 : 0x1.02739c65d58bfp+0));
	static_assert(ccm::pow(0x1.0000000000008p+0, -0x1.0000000000005p-2) == (upward ? 0x1.ffffffffffffdp-1 : 0x1.ffffffffffffcp-1));

	static_assert(ccm::powf(5.0F, -2.0F) == (upward ? 0x1.47ae16p-5F : 0x1.47ae14p-5F));
	static_assert(ccm::powf(-3.0F, -1.0F) == (downward ? -0x1.555556p-2F : -0x1.555554p-2F));
	static_assert(ccm::powf(3.0F, 0.5F) == (upward ? 0x1.bb67bp+0F : 0x1.bb67aep+0F));
	static_assert(ccm::powf(2.0F, 0.25F) == (upward ? 0x1.306fe2p0F : 0x1.306fep0F));
	static_assert(ccm::powf(10.0F, 0.25F) == (upward ? 0x1.c73d52p0F : 0x1.c73d5p0F));
	static_assert(ccm::powf(1.5F, -0x1p-100F) == (upward ? 1.0F : 0x1.fffffep-1F));
	static_assert(ccm::powf(0x1.000002p0F, 2.0F) == (upward ? 0x1.000006p0F : 0x1.000004p0F));
	static_assert(ccm::powf(-0x1.042f8p0F, 99.0F) == (downward ? -0x1.3ec14cp2F : -0x1.3ec14ap2F));

#ifdef CCMATH_HAS_PERMISSIVE_ERRNO_CONSTANTS
	using FloatBits = ccm::_internal::support::fp::FPBits<float>;
	static_assert(ccm::powf(-0x1p64F, 3.0F) == (downward ? -std::numeric_limits<float>::infinity() : -std::numeric_limits<float>::max()));
	static_assert(FloatBits{ccm::powf(-0x1p-50F, 3.0F)}.uintval() == (FloatBits::sign_mask | static_cast<unsigned>(downward)));

	using Bits = ccm::_internal::support::fp::FPBits<double>;
	static_assert(Bits{ccm::pow(0x1.4a2f1ffecd15cp-884, 5.0)}.uintval() == (upward ? 1U : 0U));
	static_assert(Bits{ccm::pow(-0x1.4a2f1ffecd15cp-884, 5.0)}.uintval() == (Bits::sign_mask | static_cast<unsigned>(downward)));
	static_assert(Bits{ccm::pow(-0x1p-215, 5.0)}.uintval() == (Bits::sign_mask | static_cast<unsigned>(downward)));
	static_assert(Bits{ccm::pow(-0x1.8p-214, 5.0)}.uintval() == (Bits::sign_mask | (downward ? 0x7aU : 0x79U)));
	static_assert(Bits{ccm::pow(0x1.44p-854, 1.25)}.uintval() == (upward ? 0x7aU : 0x79U));
#endif

	volatile float exponent = 0.25F;
	return ccm::_internal::gen::pow_gen(2.0F, exponent) == 0x1.306fep0F && ccm::_internal::gen::pow_gen(10.0F, exponent) == 0x1.c73d52p0F ? 0 : 1;
}

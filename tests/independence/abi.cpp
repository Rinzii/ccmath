#include <ccmath/__internal/config/abi.hpp>

#ifdef _MSC_VER
CCM_BEGIN_NAMESPACE
CCM_END_NAMESPACE
#else
	#include <ccmath/ccmath.hpp>
	#include <ccmath/ext/abs_diff.hpp>
	#include <ccmath/ext/clamp.hpp>
	#include <ccmath/math/numbers.hpp>

namespace
{
	[[gnu::used]] constexpr auto abi_version				= &ccm::abi_version;
	[[gnu::used]] constexpr auto abi_pi						= &ccm::numbers::pi;
	[[gnu::used]] constexpr auto abi_pi_float				= &ccm::numbers::pi_v<float>;
	[[gnu::used]] constexpr auto abi_zero					= &ccm::fp_zero;
	[[gnu::used]] constexpr double (*abi_power)(float, int) = &ccm::pow<float, int>;
	[[gnu::used]] constexpr auto abi_comparison				= &ccm::isless<int, float>;
	[[gnu::used]] constexpr auto abi_fma					= &ccm::fma<float, int, long double>;
	[[gnu::used]] constexpr auto abi_min					= &ccm::min<int, float>;
	[[gnu::used]] constexpr auto abi_clamp					= &ccm::ext::clamp<int, float, double>;
	[[gnu::used]] constexpr auto abi_distance				= &ccm::ext::abs_diff<int>;

	[[gnu::used]] constexpr auto abi_signed_sign   = &ccm::signbit<int>;
	[[gnu::used]] constexpr auto abi_unsigned_sign = &ccm::signbit<unsigned>;
	[[gnu::used]] constexpr auto abi_integer_root  = &ccm::sqrt<int>;
	[[gnu::used]] constexpr auto abi_same_min	   = &ccm::min<double, double>;
	[[gnu::used]] constexpr auto abi_same_power	   = &ccm::pow<double, double>;

	#ifdef CCM_CONFIG_NONSTANDARD_EXTENSIONS
	[[gnu::used]] constexpr unsigned (*abi_magnitude)(unsigned) = &ccm::abs<unsigned>;
	#endif
} // namespace
#endif

#ifdef CCMATH_TEST_MODULE_OPTIONS
import ccmath.all;
#else
import ccmath;
import ccmath.numbers;
import ccmath.ext;
#endif

#if defined(CCM_IF_CONSTEVAL) || defined(CCMATH_ABI_VERSION) || defined(CCM_BEGIN_NAMESPACE)
	#error Importing ccmath leaked a header macro
#endif

double (*header_sqrt())(double);
const int * header_zero();
const double * header_pi();
const double * mixed_pi();
bool header_rounds_up(ccm::ext::AR::Direction direction);
bool check_extensions();

static_assert(ccm::abs(-3) == 3);
static_assert(ccm::sin(0.0) == 0.0);
static_assert(ccm::sqrt(49) == 7.0);
static_assert(ccm::sqrtf(4.0F) == 2.0F);
static_assert(ccm::sqrtl(9.0L) == 3.0L);
static_assert(ccm::pow(2.0, 3.0) == 8.0);
static_assert(ccm::logaddexp(0.0, 0.0) > 0.69);
static_assert(ccm::fma(1.0, 2.0, 1.0) == 3.0);
static_assert(ccm::signbit(-0.0));
static_assert(ccm::isnan(ccm::nan("")));
static_assert(ccm::fpclassify(0.0) == ccm::fp_zero);
static_assert(ccm::ilogb(0.0) == ccm::ilogb_zero);
static_assert(ccm::ext::clamp(ccm::numbers::pi, 0.0, 1.0) == ccm::sqrt(1.0));

#ifdef CCMATH_TEST_MODULE_OPTIONS
	#if !defined(CCM_CONFIG_NONSTANDARD_EXTENSIONS) || !defined(CCM_CONFIG_DETERMINISTIC)
		#error The installed module must propagate both configured options
	#endif
static_assert(ccm::abs(7U) == 7U);
static_assert(ccm::fp_zero == 2);
#endif

template <typename T>
bool check_runtime_math(T x)
{
	return ccm::floor(x) == 2 && ccm::ceil(x) == 3 && ccm::trunc(x) == 2 && ccm::nearbyint(x) == 3 && ccm::rint(x) == 3 && ccm::fma(x, x, x) == 10.3125;
}

int main()
{
	volatile double x = 4.0;
	if (ccm::sqrt(x) != 2.0 || ccm::lerp(x, 8.0, 0.5) != 6.0)
	{
		return 1;
	}

	if (header_sqrt() != &ccm::sqrt<double> || header_zero() != &ccm::fp_zero || header_pi() != &ccm::numbers::pi || mixed_pi() != &ccm::numbers::pi)
	{
		return 2;
	}

	if (!header_rounds_up(ccm::ext::AR::Direction::eUp) || !check_extensions())
	{
		return 3;
	}

	volatile double fraction = 2.75;
	if (!check_runtime_math(fraction) || !check_runtime_math(static_cast<float>(fraction)))
	{
		return 4;
	}

	return 0;
}

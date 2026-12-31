#include <ccmath/ccmath.hpp>
#include <ccmath/ext/abs_diff.hpp>
#include <ccmath/ext/align.hpp>
#include <ccmath/ext/clamp.hpp>
#include <ccmath/math/numbers.hpp>
#include <ccmath/version.hpp>

#include <type_traits>

namespace v1 = ccm::abi_v1;

using Direction = v1::ext::AlignmentRounding::Direction;

using RootFunction	= double (*)(double);
using PowerFunction = double (*)(float, int);
using AlignFunction = int (*)(int) noexcept;

RootFunction header_root();
PowerFunction header_power();
const double * header_pi();
bool rounds_up(Direction direction);

template <typename T, typename = void>
inline constexpr bool has_mixed_power = false;

template <typename T>
inline constexpr bool has_mixed_power<T, std::void_t<decltype(v1::pow(T{}, 2.0))>> = true;

static_assert(CCMATH_ABI_VERSION == 1);
static_assert(ccm::abi_version == CCMATH_ABI_VERSION);
static_assert(std::is_same_v<ccm::ext::AR::Direction, Direction>);
static_assert(std::is_same_v<std::underlying_type_t<Direction>, char>);
static_assert(static_cast<char>(Direction::eUp) == 0 && static_cast<char>(Direction::eDown) == 1);

static_assert(std::is_same_v<decltype(&v1::sqrt<double>), RootFunction>);
static_assert(std::is_same_v<decltype(&v1::pow<float, int>), PowerFunction>);
static_assert(has_mixed_power<int> && !has_mixed_power<void *>);
static_assert(std::is_same_v<decltype(v1::fma(1.0F, 2, 3.0L)), long double>);
static_assert(std::is_same_v<decltype(v1::isless(1, 2.0F)), bool>);
static_assert(std::is_same_v<decltype(v1::min(1, 2.0F)), float>);
static_assert(std::is_same_v<decltype(v1::ext::clamp(1, 2.0F, 3.0)), double>);
static_assert(std::is_same_v<decltype(v1::ext::abs_diff(1, -1)), unsigned int>);
static_assert(std::is_same_v<decltype(&v1::ext::align<int, 4, Direction::eUp>), AlignFunction>);
static_assert(std::is_same_v<decltype(v1::numbers::pi), const double>);
static_assert(std::is_same_v<decltype(v1::numbers::pi_v<float>), const float>);

int main()
{
	return header_root() == &v1::sqrt<double> && header_power() == &v1::pow<float, int> && header_pi() == &v1::numbers::pi && rounds_up(Direction::eUp) ? 0 : 1;
}

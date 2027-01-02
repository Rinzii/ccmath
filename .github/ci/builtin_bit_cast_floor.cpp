#include "ccmath/__internal/support/bits.hpp"
#include "ccmath/ccmath.hpp"

#include <cstdint>

static_assert(__builtin_bit_cast(std::uint32_t, 1.0f) == 0x3f800000u);
static_assert(ccm::_internal::support::bit_cast<std::uint32_t>(-0.0f) == 0x80000000u);
static_assert(ccm::signbit(-0.0f));

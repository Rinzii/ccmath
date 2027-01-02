#include "kernels.hpp"

#include <cstdint> // IWYU pragma: keep

const volatile std::size_t ccm::bench::standard::dependency_mask = 0;

namespace ccm::bench::standard
{
#include "kernel_table.inc"
}

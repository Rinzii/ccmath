# C++20 modules

CCMath requires C++17 or later. For modules, use C++20, CMake 3.28 or newer, and a
[toolchain with module support](https://cmake.org/cmake/help/latest/manual/cmake-cxxmodules.7.html).
For example, use Ninja with GCC 15 or upstream Clang 20 and its matching clang-scan-deps.

```cmake
cmake_minimum_required(VERSION 3.28)
project(distance LANGUAGES CXX)

add_subdirectory(subprojects/ccmath)
ccmath_enable_module()

add_executable(distance main.cpp)
target_link_libraries(distance PRIVATE ccmath::module)
```

If you installed CCMath, replace <code>add_subdirectory</code> with <code>find_package(ccmath CONFIG REQUIRED)</code>.

```cpp
import ccmath;

static_assert(ccm::sqrt(25.0) == 5.0);

int main()
{
    return ccm::hypot(3.0, 4.0) == 5.0 ? 0 : 1;
}
```

Use <code>ccmath.numbers</code> for mathematical constants, <code>ccmath.ext</code> for extensions or <code>ccmath.all</code> for all three.

> [!NOTE]
> With GCC 15 or 16, include any headers before importing modules to avoid redefinition errors.

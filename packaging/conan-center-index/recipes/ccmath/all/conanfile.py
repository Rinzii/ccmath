from conan import ConanFile
from conan.tools.build import check_min_cppstd
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout
from conan.tools.files import copy, get, rmdir, save
import os

required_conan_version = ">=2.0"


class CCMathConan(ConanFile):
    name = "ccmath"
    description = "Header-only C++17 constexpr math library"
    license = "Apache-2.0 WITH LLVM-exception"
    url = "https://github.com/conan-io/conan-center-index"
    homepage = "https://github.com/Rinzii/ccmath"
    topics = ("constexpr", "cmath", "math", "header-only")
    package_type = "header-library"
    settings = "os", "arch", "compiler", "build_type"
    no_copy_source = True
    _cmake_features = "lib/cmake/ccmath/conan-ccmath-features.cmake"

    def layout(self):
        cmake_layout(self, src_folder="src")

    def package_id(self):
        self.info.clear()

    def validate(self):
        check_min_cppstd(self, 17)

    def build_requirements(self):
        self.tool_requires("cmake/[>=3.18 <4]")

    def source(self):
        get(self, **self.conan_data["sources"][self.version], strip_root=True)

    def generate(self):
        CMakeToolchain(self).generate()

    def build(self):
        CMake(self).configure()

    def package(self):
        CMake(self).install()
        rmdir(self, os.path.join(self.package_folder, "lib", "cmake"))
        save(self, os.path.join(self.package_folder, self._cmake_features),
             "target_compile_features(ccmath::ccmath INTERFACE cxx_std_17)\n")

        copy(self, "LICENSE", self.source_folder, os.path.join(self.package_folder, "licenses"))

    def package_info(self):
        self.cpp_info.bindirs = []
        self.cpp_info.libdirs = []
        self.cpp_info.defines = ["CCM_CONFIG_USE_RT_SIMD"]
        self.cpp_info.set_property("cmake_build_modules", [self._cmake_features])

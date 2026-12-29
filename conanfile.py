# NOTE: based on the recipe maintained in conan-center-index (recipes/hsmcpp/all/conanfile.py).
#       Deviations (keep them minimal to be able to sync both files):
#         - sources are taken from this repository instead of conandata.yml (see set_version() and export_sources())
#         - test_package_folder points to tests/conan_test_package
#         - package_info() does not hardcode compile definitions: CMake defaults are used
from conan import ConanFile
from conan.tools.build import check_min_cppstd
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout
from conan.tools.files import copy, load, rmdir, rm
import os
import re


required_conan_version = ">=2.1"


class HsmcppConan(ConanFile):
    name = "hsmcpp"
    package_type = "static-library"
    description = "C++ based Hierarchical / Finite State Machine library oriented for embedded and RTOS systems"
    license = "MIT"
    url = "https://github.com/igor-krechetov/hsmcpp"
    homepage = "https://github.com/igor-krechetov/hsmcpp"
    topics = ("fsm", "hsm", "state-machine", "hierarchical", "embedded", "scxml")
    settings = "os", "compiler", "build_type", "arch"
    options = {"fPIC": [True, False]}
    default_options = {"fPIC": True}
    implements = ["auto_shared_fpic"]
    test_package_folder = "tests/conan_test_package"

    def set_version(self):
        # single source of truth is PROJECT_VERSION in CMakeLists.txt
        if not self.version:
            content = load(self, os.path.join(self.recipe_folder, "CMakeLists.txt"))
            self.version = re.search(r'set\(PROJECT_VERSION "([^"]+)"\)', content).group(1)

    def export_sources(self):
        for item in ["CMakeLists.txt", "version.in", "LICENSE"]:
            copy(self, item, src=self.recipe_folder, dst=self.export_sources_folder)
        for folder in ["cmake", "include", "src", "tools", "pkgconfig"]:
            copy(self, "*", src=os.path.join(self.recipe_folder, folder), dst=os.path.join(self.export_sources_folder, folder))

    def layout(self):
        cmake_layout(self)

    def validate(self):
        check_min_cppstd(self, 11)

    def generate(self):
        tc = CMakeToolchain(self)
        tc.cache_variables["HSMBUILD_TARGET"] = "library"
        tc.cache_variables["HSMBUILD_PLATFORM"] = "windows" if self.settings.os == "Windows" else "posix"
        tc.cache_variables["HSMBUILD_TESTS"] = False
        tc.cache_variables["HSMBUILD_EXAMPLES"] = False
        tc.cache_variables["HSMBUILD_DEBUGGING"] = False
        tc.cache_variables["HSMBUILD_DISPATCHER_STD"] = True
        tc.cache_variables["HSMBUILD_PIC"] = bool(self.options.get_safe("fPIC", True))
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        copy(self, "LICENSE", src=self.source_folder, dst=os.path.join(self.package_folder, "licenses"))
        cmake = CMake(self)
        cmake.install()
        rmdir(self, os.path.join(self.package_folder, "lib", "pkgconfig"))
        rm(self, "*", os.path.join(self.package_folder, "lib", "cmake", "hsmcpp"), excludes="scxml2gen*")

    def package_info(self):
        # INFO: generateHsm() CMake macro
        self.cpp_info.builddirs.append(os.path.join("lib", "cmake", "hsmcpp", "scxml2gen"))
        self.cpp_info.set_property("cmake_build_modules", [os.path.join("lib", "cmake", "hsmcpp", "scxml2gen", "CMakeLists.txt")])

        self.cpp_info.components["core"].libs = ["hsmcpp"]
        if self.settings.os in ["Linux", "FreeBSD"]:
            self.cpp_info.components["core"].system_libs.append("pthread")

        self.cpp_info.components["std"].libs = ["hsmcpp_std"]
        self.cpp_info.components["std"].requires = ["core"]

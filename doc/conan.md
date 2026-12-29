# Conan packaging guide

hsmcpp is available on [ConanCenter](https://conan.io/center/recipes/hsmcpp). This repository also contains a `conanfile.py` recipe
that builds the package from the local source tree. It is useful for testing changes before a release and for private remotes.

## 1) What the package contains
- `hsmcpp::core`: the core library (`libhsmcpp`).
- `hsmcpp::std`: the `HsmEventDispatcherSTD` dispatcher (`libhsmcpp_std`). It requires `core`.
- `hsmcpp::hsmcpp`: a global target that includes both components.
- The `generateHsm()` CMake function from `scxml2gen`, loaded automatically by `find_package(hsmcpp)`. It needs Python 3 (with the
  `Interpreter` and `Development` components) on the machine that builds the consumer project.

Other dispatchers (GLib, GLibmm, Qt, SingleThread, FreeRTOS) are not packaged yet. The library is built as a static library with
debugging support disabled (`HSMBUILD_DEBUGGING=OFF`). All other CMake options keep their defaults. The only Conan option is `fPIC`
(default `True`, passed to CMake as `HSMBUILD_PIC`).

## 2) Using the package from ConanCenter
`conanfile.txt`:

```ini
[requires]
hsmcpp/1.2.2

[generators]
CMakeDeps
CMakeToolchain
```

`CMakeLists.txt`:

```cmake
find_package(hsmcpp REQUIRED CONFIG)

target_link_libraries(my_app PRIVATE hsmcpp::hsmcpp)
```

```bash
conan install . --build=missing
cmake --preset conan-release   # preset name depends on your layout and build type
cmake --build --preset conan-release
```

See `examples/07_build/using_conan` for a complete project.

## 3) Building the package from this repository
Prerequisites: Conan 2.1+, CMake 3.16+ and a C++11 capable compiler.

```bash
python3 -m pip install --upgrade conan
conan profile detect --force
conan create . --build=missing
```

The command builds `hsmcpp`, installs it into the local Conan cache and runs `tests/conan_test_package`. The package version is read from
`PROJECT_VERSION` in `CMakeLists.txt`, and the sources are taken from the working tree. `conan create . --version=<X.Y.Z>` overrides the
version.

Consume the locally built package the same way as in section 2, using the version from `CMakeLists.txt`.

## 4) Relation to the ConanCenter recipe
`conanfile.py` is based on the recipe in [conan-center-index](https://github.com/conan-io/conan-center-index/tree/master/recipes/hsmcpp).
Keep both files as similar as possible. The deviations are:
- Sources come from this repository, not from `conandata.yml`. The version is read from `CMakeLists.txt`.
- The test package is located in `tests/conan_test_package`.
- `package_info()` does not set compile definitions. CMake defaults are used.

A new ConanCenter version needs only a pull request to `conan-center-index` that adds the release to `config.yml` and
`all/conandata.yml` (source URL and sha256 of the release tag archive). It does not need a change to this repository, unless the
recipe itself changed.

## 5) Upload to a private remote
```bash
conan remote add myremote https://<your-conan-server>/artifactory/api/conan/conan-local
conan remote login myremote <username>
conan upload "hsmcpp/<X.Y.Z>" -r=myremote --confirm
```

Add `--only-recipe` to upload the recipe without binaries.

## 6) Cross-compilation
Conan 2 uses two profiles: the build profile (`-pr:b`) describes the machine running Conan, and the host profile (`-pr:h`)
describes the machine where the binaries will run.

The recipe maps the Conan host OS to the CMake `HSMBUILD_PLATFORM` this way:
- `Windows` -> `windows`
- every other OS (Linux, FreeBSD, macOS, QNX/`Neutrino`) -> `posix`

QNX does not get its own platform in the recipe yet, so `cmake/platforms/qnx.cmake` is not used for Conan builds.

Example host profile `profiles/linux-gcc`:

```ini
[settings]
os=Linux
arch=x86_64
compiler=gcc
compiler.version=13
compiler.libcxx=libstdc++11
build_type=Release
```

```bash
conan create . -pr:b=default -pr:h=profiles/linux-gcc --build=missing
```

For other targets, create a profile with the matching `os`, `arch` and `compiler` settings. For QNX cross builds, the QNX SDK
environment must be available so that CMake can find the compiler and sysroot.

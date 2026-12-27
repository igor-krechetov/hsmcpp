#!/usr/bin/env python3
"""Verify the header layout produced by `cmake --install`.

Regression guard for the install step: headers must land under <prefix>/include/hsmcpp/ with the same
relative path they have in include/hsmcpp/ (plus the generated version.hpp at the top level). A broken
relative-path computation shows up as stray directories, for example the absolute build path appended
to the destination (a hard error on Windows).

The script configures, builds and installs the library itself, in a build directory OUTSIDE of the
source tree, the way package managers (Conan, vcpkg) do. The regular CI build directory is inside the
source tree and does not reproduce path bugs that depend on the build directory location.

Usage: install_check.py <build_type> [<src_dir>]

The script is project specific, so it lives in the hsmcpp repository. The shared build workflow
(hsm-github-workflows build.yml) calls it through the `install_check_script` input.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

REQUIRED = [
    "hsm.hpp",
    "HsmTypes.hpp",
    "version.hpp",
    "os/os.hpp",
    "os/backends/common/LockGuard.hpp",
    "os/backends/common/UniqueLock.hpp",
    "os/backends/common/CriticalSection.hpp",
]


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)

    build_type = sys.argv[1]
    if build_type not in ("Debug", "Release", "RelWithDebInfo", "MinSizeRel"):
        sys.exit(f"FAIL: invalid build type '{build_type}'. Usage: install_check.py <build_type> [<src_dir>]")
    src_dir = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[2]
    src_include = src_dir / "include" / "hsmcpp"

    with tempfile.TemporaryDirectory() as tmp:
        build_dir = Path(tmp) / "b" / "build" / build_type  # same shape as a Conan build folder
        prefix = Path(tmp) / "prefix"
        build_dir.mkdir(parents=True)

        # same selection as conanfile.py (_get_hsmbuild_platform)
        platform = "windows" if sys.platform == "win32" else "posix"

        steps = [
            ["cmake", "-S", str(src_dir), "-B", str(build_dir), f"-DCMAKE_BUILD_TYPE={build_type}",
             "-DHSMBUILD_TARGET=library", f"-DHSMBUILD_PLATFORM={platform}", "-DHSMBUILD_TESTS=OFF",
             "-DHSMBUILD_EXAMPLES=OFF", "-DHSMBUILD_DEBUGGING=OFF"],
            ["cmake", "--build", str(build_dir), "--config", build_type],
            ["cmake", "--install", str(build_dir), "--prefix", str(prefix), "--config", build_type],
        ]
        for cmd in steps:
            print("RUN:", " ".join(cmd), flush=True)
            if subprocess.run(cmd).returncode != 0:
                sys.exit(f"FAIL: {' '.join(cmd[:2])} failed")

        inc = prefix / "include" / "hsmcpp"
        if not inc.is_dir():
            sys.exit(f"FAIL: {inc} was not created")

        errors = []

        for rel in REQUIRED:
            if not (inc / rel).is_file():
                errors.append(f"missing installed header: include/hsmcpp/{rel}")

        # Every installed file must exist at the same relative path in the source tree. version.hpp is
        # generated from version.hpp.in. Anything else is a stray path.
        for f in sorted(p for p in inc.rglob("*") if p.is_file()):
            rel = f.relative_to(inc).as_posix()
            if rel != "version.hpp" and not (src_include / rel).is_file():
                errors.append(f"unexpected installed file: include/hsmcpp/{rel}")

        # Nothing may be written outside of the prefix (an absolute path appended to the destination
        # is rejected by CMake on Linux and mangled on Windows, so also look for drive letters)
        for f in prefix.rglob("*"):
            if ":" in f.relative_to(prefix).as_posix():
                errors.append(f"suspicious installed path: {f.relative_to(prefix).as_posix()}")

        if errors:
            print("\n".join("FAIL: " + e for e in errors))
            sys.exit(1)

        count = sum(1 for p in inc.rglob("*") if p.is_file())
        print(f"OK: {count} headers installed with the expected layout")


if __name__ == "__main__":
    main()

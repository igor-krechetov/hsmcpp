BUILD_DIR := "./build"
CMAKE_TOOL := "cmake"

# --------------------------------------------------
# BUILD & RUN
clean:
    #!/usr/bin/env bash
    if [ -d {{BUILD_DIR}} ]; then
        cd {{BUILD_DIR}}
        rm -Rvf ./*
    else
        echo "No build directory found";
    fi

# TODO: use scripts
# Configure the CMake build.
#   mode="default"         the project defaults (STD dispatcher + tests),
#                          leaving every CMake option at its own default.
#   mode="all_dispatchers" enable EVERY dispatcher (GLib, GLibmm, std,
#                          single-threaded, Qt) with tests, so `test_all`
#                          exercises the whole matrix in one build.
#   mode="coverage"        all_dispatchers + HSMBUILD_CODECOVERAGE
#                          instrumentation (no examples), as needed by
#                          `test_coverage`.
configure mode="default":
    #!/usr/bin/env bash
    set -euxo pipefail
    unset Qt5_DIR
    export PATH=$PATH:~/Qt/6.8.3/gcc_64/bin
    mkdir -p {{BUILD_DIR}}
    cd {{BUILD_DIR}}
    # the library does not enforce a C++ standard itself: always verify that C++11 is enough
    cmake_args=(-DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_INSTALL_PREFIX=/usr \
                -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_STANDARD_REQUIRED=ON -DCMAKE_CXX_EXTENSIONS=OFF)
    case "{{mode}}" in
        default)
            ;;
        all_dispatchers | coverage)
            cmake_args+=(-DHSMBUILD_VERBOSE=OFF \
                         -DHSMBUILD_DISPATCHER_GLIB=ON \
                         -DHSMBUILD_DISPATCHER_GLIBMM=ON \
                         -DHSMBUILD_DISPATCHER_STD=ON \
                         -DHSMBUILD_DISPATCHER_SINGLETHREAD=ON \
                         -DHSMBUILD_DISPATCHER_QT=ON \
                         -DHSMBUILD_TESTS=ON \
                         -DHSMBUILD_DEBUGGING=ON \
                         -DHSMBUILD_CLANGTIDY=OFF)
            if [ "{{mode}}" = "coverage" ]; then
                cmake_args+=(-DHSMBUILD_EXAMPLES=OFF \
                             -DHSMBUILD_CODECOVERAGE=ON)
            fi
            ;;
        *)
            echo "Unknown mode '{{mode}}' (expected: default | coverage | all_dispatchers)" >&2
            exit 1
            ;;
    esac
    {{CMAKE_TOOL}} "${cmake_args[@]}" ..

# Build and test the option combinations listed in scripts/build/posix/matrix.yaml (same as CI).
# Examples: just test_matrix --list | just test_matrix --group core-std | just test_matrix --only disp-std
test_matrix *args:
    python3 ./scripts/build/posix/matrix.py {{args}}

# TODO: use scripts
# Pass a configure mode (default | coverage | all_dispatchers); see `configure`.
build mode="default": (configure mode)
    #!/usr/bin/env bash
    set -euxo pipefail
    mkdir -p {{BUILD_DIR}}
    cd {{BUILD_DIR}}
    clear
    make -j5
    pwd

run:
    {{BUILD_DIR}}/src/hsm_ide

build_run: build run

clean_build: clean build

# --------------------------------------------------
# VALIDATION
test: build
    ctest --test-dir {{BUILD_DIR}}

# Build EVERY dispatcher (GLib, GLibmm, std, single-threaded, Qt) with tests and
# run the full ctest suite across all of them in one build.
test_all: (build "all_dispatchers")
    ctest --test-dir {{BUILD_DIR}} --output-on-failure

# Heap usage benchmark of the library (STD dispatcher). Compares with tests/memory/baseline.txt.
memory: build
    {{BUILD_DIR}}/tests/memory/memory_benchmark --check tests/memory/baseline.txt

# Re-measure and overwrite tests/memory/baseline.txt (review the diff before committing!)
memory_update_baseline: build
    {{BUILD_DIR}}/tests/memory/memory_benchmark --update tests/memory/baseline.txt

list_tests:
    ctest --test-dir {{BUILD_DIR}} -N

list_test_usecases testname:
    {{BUILD_DIR}}/tests/{{testname}} -functions

one_test testname: build
    ctest --test-dir {{BUILD_DIR}} -R {{testname}}

test_usecase testname usecase:
    {{BUILD_DIR}}/tests/{{testname}} {{usecase}} -maxwarnings 100000

test_coverage: (build "coverage")
    #!/usr/bin/env bash
    set -euxo pipefail
    SOURCE_DIR="$(pwd)"
    cd {{BUILD_DIR}}
    BUILD_DIR_ABS="$(pwd)"
    "$SOURCE_DIR/scripts/test/ubuntu/test.sh" "$BUILD_DIR_ABS" "$SOURCE_DIR"
    "$SOURCE_DIR/scripts/test/ubuntu/coverage.sh" "$BUILD_DIR_ABS"
    genhtml ./coverage.info --output-directory out
    echo ""
    echo "Coverage report: $BUILD_DIR_ABS/out/index.html"

test_for_traceability:
    #!/usr/bin/env bash
    set -euo pipefail
    OUT={{BUILD_DIR}}/requirements
    mkdir -p "$OUT"

    # Produce GoogleTest's NATIVE xml per dispatcher binary (preserves the
    # TEST_REQUIREMENTS RecordProperty entries that `ctest --output-junit` drops). Driven
    # through ctest via the per-binary `<target>_trace` tests registered in
    # tests/CMakeLists.txt, so ctest remains the test driver.
    mkdir -p {{BUILD_DIR}}/gtest-xml
    rm -f {{BUILD_DIR}}/gtest-xml/*.xml
    # Run only the native-XML trace tests (one per dispatcher binary).
    ctest --test-dir {{BUILD_DIR}} -R '_trace$' --output-on-failure

# --------------------------------------------------
# UTILS
format:
    #!/usr/bin/env bash
    set -euo pipefail
    ./scripts/local/format.sh ./

# --------------------------------------------------
# PYTHON TOOLS

# Run the scxml2gen pytest suite (needs only pytest; the tool is stdlib-only).
# Scratch output goes below the build dir, not /tmp.
test_scxml2gen:
    PYTHONDONTWRITEBYTECODE=1 python3 -m pytest tools/scxml2gen/tests -q -p no:cacheprovider --basetemp={{BUILD_DIR}}/scxml2gen_pytest

# --------------------------------------------------
# REQUIREMENTS

# Validate the TRLC requirements only (fast, CI-friendly).
req_validate:
    trlc --brief requirements/

# Build the requirements documentation.
#   just req_build         requirements only (validate TRLC + render the doc)
#   just req_build full    also add STATIC code + test traceability columns
#                          (runs doxygen and the source tag scan)
req_build mode="req":
    #!/usr/bin/env bash
    set -euo pipefail
    OUT={{BUILD_DIR}}/requirements
    mkdir -p "$OUT"
    # Validate the TRLC model + requirements.
    trlc requirements/
    if [ "{{mode}}" = "full" ]; then
        # STATIC traceability for the DOC: doxygen resolves the code entities
        # carrying @requirement, and a source scan reads the TEST_REQUIREMENTS test
        # tags. Both are design intent (no execution) — exactly what the doc
        # reflects. Execution evidence is `just req_trace` (LOBSTER report).
        doxygen config/lobster/Doxyfile
        python3 scripts/requirements/doxygen_to_lobster.py --all {{BUILD_DIR}}/doxygen/xml "$OUT/code.lobster"
        python3 scripts/requirements/extract_cpp_trace.py --tests "$OUT/tests_static.lobster" tests
        # Python sources (scxml2gen): lobster-python tags -> separate .lobster
        # files that lobster.conf adds as extra sources of Code / Unit Tests.
        lobster-python --out "$OUT/code_py.lobster" tools/scxml2gen/scxml2gen.py
        lobster-python --activity --out "$OUT/tests_py.lobster" tools/scxml2gen/tests
        python3 scripts/requirements/render_html.py "$OUT/hsmcpp_requirements.html"
    else
        # Requirements only — no code/test columns.
        python3 scripts/requirements/render_html.py --no-trace "$OUT/hsmcpp_requirements.html"
    fi

req_coverage: (req_build "full") req_trace_tests
    #!/usr/bin/env bash
    set -euo pipefail
    OUT={{BUILD_DIR}}/requirements
    mkdir -p "$OUT"
    # 1. Extract requirement trace data (SYS + SW) from the TRLC sources.
    lobster-trlc --config config/lobster/lobster-trlc.yaml --out "$OUT/reqs.lobster" \
        requirements/model/hsmcpp.rsl \
        requirements/system_requirements.trlc \
        requirements/software_requirements.trlc \
        requirements/terminology.trlc
    # 2. LOBSTER 1.0.6 dropped the "with kind" source filter, so split the
    #    combined requirements file into per-level files by item kind.
    python3 scripts/requirements/split_reqs.py "$OUT/reqs.lobster" \
        "$OUT/sys.lobster" "$OUT/sw.lobster"
    # 3. code.lobster is produced by req_build (doxygen --all); reuse it here.
    # 4. Test evidence for the coverage report. `just req_trace` writes an
    #    EXECUTED tests.lobster (runtime proof). Absent that, fall back to the
    #    STATIC test links so the report still renders (design intent only).
    if [ ! -f "$OUT/tests.lobster" ]; then
        cp "$OUT/tests_static.lobster" "$OUT/tests.lobster"
    fi
    # 5. Build the traceability report and render HTML.
    cp config/lobster/lobster.conf "$OUT/lobster.conf"
    ( cd "$OUT" && lobster-report --lobster-config lobster.conf --out report.lobster \
        && lobster-html-report report.lobster --out hsmcpp_coverage.html )
    echo ""
    echo "Coverage report:  $OUT/hsmcpp_coverage.html"
    echo "Requirement doc:  $OUT/hsmcpp_requirements.html"


req_coverage_build: build req_coverage

# --------------------------------------------------
# INTERNAL

req_trace_tests:
    #!/usr/bin/env bash
    set -euo pipefail
    OUT={{BUILD_DIR}}/requirements
    mkdir -p "$OUT"

    # Merge the per-dispatcher native GTest XMLs into ONE deduplicated test trace,
    # keyed on the test's source file:line so a test compiled into every
    # dispatcher binary is linked to its requirements exactly once (the dispatcher
    # list is preserved on the item).
    python3 scripts/requirements/merge_gtest_trace.py "$OUT/tests.lobster" {{BUILD_DIR}}/gtest-xml
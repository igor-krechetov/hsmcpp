# Memory tests. Linux/STD dispatcher only (scope variables HSMCPP_STD_* come from tests/CMakeLists.txt).

# Heap usage benchmark with baseline gating (runs under ctest as "memory_benchmark")
add_executable(memory_benchmark memory_benchmark.cpp AllocTracker.cpp)
target_compile_features(memory_benchmark PRIVATE cxx_std_17)
target_compile_definitions(memory_benchmark PUBLIC -DTEST_HSM_STD)
target_include_directories(memory_benchmark PRIVATE ${HSMCPP_STD_INCLUDE} ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(memory_benchmark PRIVATE ${HSMCPP_STD_LIB})
target_compile_options(memory_benchmark PRIVATE ${HSMCPP_STD_CXX_FLAGS})
add_test(NAME memory_benchmark
         COMMAND memory_benchmark --check ${CMAKE_CURRENT_SOURCE_DIR}/baseline.txt)

# Legacy mallinfo-based tool (kept for now)
include(CheckSymbolExists)
CHECK_SYMBOL_EXISTS(mallinfo2 malloc.h MALLINFO2_EXISTS)

if (MALLINFO2_EXISTS)
    add_executable(test_memory_footprint test_memory_footprint.cpp)
    target_compile_definitions(test_memory_footprint PUBLIC -DTEST_HSM_STD)
    target_include_directories(test_memory_footprint PRIVATE ${HSMCPP_STD_INCLUDE})
    target_link_libraries(test_memory_footprint PRIVATE ${HSMCPP_STD_LIB})
    target_compile_options(test_memory_footprint PRIVATE ${HSMCPP_STD_CXX_FLAGS})
else()
    message("[SKIP] test_memory_footprint: mallinfo2 symbol not found (check glib version; version 2.33 or newer is required)")
endif()

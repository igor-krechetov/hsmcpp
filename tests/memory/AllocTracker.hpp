// Copyright (C) 2026 Ihor Krechetov
// Distributed under MIT license. See file LICENSE for details
#ifndef HSMCPP_TESTS_MEMORY_ALLOCTRACKER_HPP
#define HSMCPP_TESTS_MEMORY_ALLOCTRACKER_HPP

#include <cstddef>

// Process-wide heap accounting based on replaced global operator new/delete (see AllocTracker.cpp).
// Only the sizes REQUESTED by the program are counted, so numbers do not depend on malloc internals
// (arenas, bin rounding, fragmentation) and are identical for every thread. Link AllocTracker.cpp into
// the executable to activate it.
namespace alloctracker {

struct Snapshot {
    long long liveBytes;  // currently allocated bytes
    long long peakBytes;  // max liveBytes since last resetPeak()
    long long allocs;     // number of allocations since process start
    long long frees;      // number of deallocations since process start
    long long totalBytes; // sum of all requested bytes since process start (never decreases)
};

Snapshot snapshot();

// sets peak to the current live value
void resetPeak();

// Waits until no allocations happen for a short period (lets worker threads finish bookkeeping).
void settle();

}  // namespace alloctracker

#endif

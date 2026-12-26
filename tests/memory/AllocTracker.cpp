// Copyright (C) 2026 Ihor Krechetov
// Distributed under MIT license. See file LICENSE for details
#include "AllocTracker.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <thread>

namespace {

constexpr std::size_t HEADER = 16;  // keeps default 16-byte alignment of the returned pointer

std::atomic<long long> gLive{0};
std::atomic<long long> gPeak{0};
std::atomic<long long> gAllocs{0};
std::atomic<long long> gFrees{0};
std::atomic<long long> gTotal{0};

void onAlloc(const std::size_t size) {
    const long long live = gLive.fetch_add(static_cast<long long>(size), std::memory_order_relaxed) + static_cast<long long>(size);
    long long peak = gPeak.load(std::memory_order_relaxed);

    while (live > peak && !gPeak.compare_exchange_weak(peak, live, std::memory_order_relaxed)) {
    }

    gAllocs.fetch_add(1, std::memory_order_relaxed);
    gTotal.fetch_add(static_cast<long long>(size), std::memory_order_relaxed);
}

void onFree(const std::size_t size) {
    gLive.fetch_sub(static_cast<long long>(size), std::memory_order_relaxed);
    gFrees.fetch_add(1, std::memory_order_relaxed);
}

void* trackedAlloc(const std::size_t size) {
    void* base = std::malloc(size + HEADER);

    if (nullptr == base) {
        return nullptr;
    }

    *static_cast<std::size_t*>(base) = size;
    onAlloc(size);
    return static_cast<char*>(base) + HEADER;
}

void trackedFree(void* ptr) {
    if (nullptr != ptr) {
        void* base = static_cast<char*>(ptr) - HEADER;

        onFree(*static_cast<std::size_t*>(base));
        std::free(base);
    }
}

// user pointer = base + align; header lives right before the user pointer
void* trackedAlignedAlloc(const std::size_t size, const std::size_t align) {
    const std::size_t a = (align < HEADER) ? HEADER : align;
    void* base = nullptr;

    if (0 != posix_memalign(&base, a, size + a)) {
        return nullptr;
    }

    char* user = static_cast<char*>(base) + a;

    *reinterpret_cast<std::size_t*>(user - HEADER) = size;
    onAlloc(size);
    return user;
}

void trackedAlignedFree(void* ptr, const std::size_t align) {
    if (nullptr != ptr) {
        const std::size_t a = (align < HEADER) ? HEADER : align;
        char* user = static_cast<char*>(ptr);

        onFree(*reinterpret_cast<std::size_t*>(user - HEADER));
        std::free(user - a);
    }
}

}  // namespace

namespace alloctracker {

Snapshot snapshot() {
    return {gLive.load(), gPeak.load(), gAllocs.load(), gFrees.load(), gTotal.load()};
}

void resetPeak() {
    gPeak.store(gLive.load());
}

void settle() {
    int stable = 0;
    long long prev = gAllocs.load() + gFrees.load();

    for (int i = 0; i < 400 && stable < 3; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        const long long cur = gAllocs.load() + gFrees.load();

        stable = (cur == prev) ? stable + 1 : 0;
        prev = cur;
    }
}

}  // namespace alloctracker

void* operator new(std::size_t size) {
    void* p = trackedAlloc(size);

    if (nullptr == p) {
        throw std::bad_alloc();
    }

    return p;
}

void* operator new[](std::size_t size) {
    return operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    return trackedAlloc(size);
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return trackedAlloc(size);
}

void* operator new(std::size_t size, std::align_val_t align) {
    void* p = trackedAlignedAlloc(size, static_cast<std::size_t>(align));

    if (nullptr == p) {
        throw std::bad_alloc();
    }

    return p;
}

void* operator new[](std::size_t size, std::align_val_t align) {
    return operator new(size, align);
}

void operator delete(void* p) noexcept {
    trackedFree(p);
}

void operator delete[](void* p) noexcept {
    trackedFree(p);
}

void operator delete(void* p, std::size_t) noexcept {
    trackedFree(p);
}

void operator delete[](void* p, std::size_t) noexcept {
    trackedFree(p);
}

void operator delete(void* p, const std::nothrow_t&) noexcept {
    trackedFree(p);
}

void operator delete[](void* p, const std::nothrow_t&) noexcept {
    trackedFree(p);
}

void operator delete(void* p, std::align_val_t align) noexcept {
    trackedAlignedFree(p, static_cast<std::size_t>(align));
}

void operator delete[](void* p, std::align_val_t align) noexcept {
    trackedAlignedFree(p, static_cast<std::size_t>(align));
}

void operator delete(void* p, std::size_t, std::align_val_t align) noexcept {
    trackedAlignedFree(p, static_cast<std::size_t>(align));
}

void operator delete[](void* p, std::size_t, std::align_val_t align) noexcept {
    trackedAlignedFree(p, static_cast<std::size_t>(align));
}

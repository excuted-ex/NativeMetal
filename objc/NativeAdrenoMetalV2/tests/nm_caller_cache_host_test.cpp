// SPDX-License-Identifier: BSD-2-Clause-Patent
// c++ -std=c++17 -pthread -fsanitize=address,undefined nm_caller_cache_host_test.cpp && ./a.out
#undef NDEBUG
#include "../NativeMetalCallerCache.hpp"
#include <cassert>
#include <cstdio>
#include <thread>
#include <vector>
using namespace nm_caller;

static const char *path_for(uintptr_t a) {
    switch ((a >> 4) % 5) {
        case 0: return "/System/Library/PrivateFrameworks/WebCore.framework/Frameworks/libANGLE-shared.dylib";
        case 1: return "/System/Library/PrivateFrameworks/WebGPU.framework/WebGPU";
        case 2: return "/System/Library/PrivateFrameworks/RenderBox.framework/RenderBox";
        case 3: return "/System/Library/Frameworks/QuartzCore.framework/QuartzCore";
        default: return nullptr;
    }
}

int main() {
    static Cache c;
    int calls = 0;
    auto look = [&](uintptr_t a) { ++calls; return path_for(a); };
    const uint64_t want[5] = {kAngleOrWebGpu, kAngleOrWebGpu, kRenderBox, 0, 0};
    const uintptr_t base = 0x198000000;
    for (int round = 0; round < 1000; ++round)
        for (uintptr_t i = 0; i < 5; ++i) assert(c.flags(base + i * 16, look) == want[((base >> 4) + i) % 5]);
    assert(calls == 5); // negatives are memoised too
    assert(c.flags((base + 16) | (0x5aULL << 48), look) == want[((base >> 4) + 1) % 5] && calls == 5); // PAC bits ignored

    // Colliding and concurrent use must never return another address's answer.
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([t] {
            for (uintptr_t i = 0; i < 400000; ++i) {
                const uintptr_t a = base + ((i * 7919 + t) % 20000) * 4;
                assert(c.flags(a, path_for) == classify_path(path_for(a)));
            }
        });
    for (auto &t : threads) t.join();
    puts("nm_caller_cache: ok");
}

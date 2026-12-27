// SPDX-License-Identifier: BSD-2-Clause-Patent
// Per-return-address memo for caller-image checks. `dladdr` walks every loaded image, and
// `supportsFamily:` runs many times per frame on the CoreAnimation render thread, so each caller
// address is classified once. Entries are never invalidated: the images involved live in the dyld
// shared cache and are not unloaded.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nm_caller {

constexpr uint64_t kAddressMask = (1ULL << 48) - 1; // drops PAC/TBI bits
constexpr uint64_t kAngleOrWebGpu = 1ULL << 60;
constexpr uint64_t kRenderBox = 1ULL << 61;
constexpr uint64_t kValid = 1ULL << 62;
constexpr size_t kSlots = 1024; // power of two, 8 KiB

inline uint64_t classify_path(const char *path) {
    if (!path) return 0;
    uint64_t flags = 0;
    if (strstr(path, "libANGLE-shared.dylib") || strstr(path, "/WebGPU.framework/")) flags |= kAngleOrWebGpu;
    if (strstr(path, "/RenderBox.framework/")) flags |= kRenderBox;
    return flags;
}

// Direct mapped and lock-free: address and flags share one word, so a reader sees either a complete
// entry or a miss. A collision only costs another lookup.
class Cache {
public:
    // `lookup(address)` returns the containing image path or nullptr.
    template <typename Lookup>
    uint64_t flags(uintptr_t raw, Lookup lookup) {
        const uint64_t address = static_cast<uint64_t>(raw) & kAddressMask;
        std::atomic<uint64_t> &slot = _slots[((address >> 2) ^ (address >> 14)) & (kSlots - 1)];
        const uint64_t entry = slot.load(std::memory_order_relaxed);
        if ((entry & kValid) && (entry & kAddressMask) == address) return entry & (kAngleOrWebGpu | kRenderBox);
        const uint64_t found = classify_path(lookup(raw));
        slot.store(kValid | found | address, std::memory_order_relaxed);
        return found;
    }

private:
    std::atomic<uint64_t> _slots[kSlots] = {};
};

} // namespace nm_caller

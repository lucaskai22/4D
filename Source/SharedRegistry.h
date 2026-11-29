#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <cstdint>
#include <memory>

// A plugin can't read other tracks' faders from the DAW. Instead, every instance of 3D SPACE set to
// "Node" publishes its data (level, fader, position) into this registry, and the instance set to
// "Hub" reads it. The registry lives in a small memory-mapped file, so it works between plugins in
// the same process AND between processes (hosts that sandbox plugins). Everything is lock-free.

namespace space
{
struct Slot
{
    std::atomic<uint64_t> owner;        // 0 = free
    std::atomic<int64_t>  heartbeat;    // wall-clock ms of the last sign of life
    std::atomic<float>    peakL, peakR, rms;                    // linear
    std::atomic<float>    faderDb, azimuth, elevation, distance;
    std::atomic<int32_t>  group, muted;

    // hub -> node move request (applied by the node on its message thread)
    std::atomic<uint32_t> reqSeq;
    std::atomic<float>    reqAz, reqEl, reqDist;

    char name[48];                      // UTF-8, always null-terminated
};

static_assert (std::atomic<uint64_t>::is_always_lock_free, "needs lock-free 64 bit atomics");
static_assert (std::atomic<int64_t>::is_always_lock_free,  "needs lock-free 64 bit atomics");
static_assert (std::atomic<float>::is_always_lock_free,    "needs lock-free float atomics");
static_assert (std::atomic<int32_t>::is_always_lock_free,  "needs lock-free int atomics");

class SharedRegistry
{
public:
    static constexpr int     maxSlots = 128;
    static constexpr int64_t staleMs  = 4000;

    static SharedRegistry& get();

    Slot* claim (uint64_t instanceId);
    void  release (Slot* slot, uint64_t instanceId) noexcept;

    Slot* at (int index) noexcept                       { return slots + index; }
    int   indexOf (const Slot* s) const noexcept        { return (int) (s - slots); }
    bool  isShared() const noexcept                     { return mapped != nullptr; }

    static bool isAlive (const Slot& s, int64_t nowMs) noexcept
    {
        return s.owner.load (std::memory_order_relaxed) != 0
            && (nowMs - s.heartbeat.load (std::memory_order_relaxed)) < staleMs;
    }

private:
    SharedRegistry();
    ~SharedRegistry();
    SharedRegistry (const SharedRegistry&) = delete;
    SharedRegistry& operator= (const SharedRegistry&) = delete;

    std::unique_ptr<juce::MemoryMappedFile> mapped;
    void* fallbackMemory = nullptr;     // used only if the shared file can't be mapped
    Slot* slots = nullptr;
};

} // namespace space

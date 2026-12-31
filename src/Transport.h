// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "AudioCore.h"
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace bridge {
struct Endpoint {
    std::string id, name;
    bool operator==(const Endpoint& other) const { return id == other.id && name == other.name; }
};
struct Snapshot { std::vector<Endpoint> endpoints; std::string selected, status; };

class Transport {
public:
    Transport();
    ~Transport();
    Transport(const Transport&) = delete;
    Transport& operator=(const Transport&) = delete;
    void enable(bool value) noexcept;
    bool isEnabled() const noexcept { return enabled.load(); }
    void select(std::string id);
    Snapshot snapshot() const;
    void prepare(double sampleRate) noexcept;
    void release() noexcept;
    void setRealtime(bool realtime, std::size_t block) noexcept;
    bool sending() const noexcept { return enabled.load(std::memory_order_relaxed)
        && ready.load(std::memory_order_acquire) && hostActive.load(std::memory_order_relaxed)
        && realTime.load(std::memory_order_relaxed)
        && connectedRevision.load(std::memory_order_acquire) == configRevision.load(std::memory_order_acquire); }
    void push(Stereo s) noexcept { (void) ring.push(s); }
    // Called only by the device's render callback; never blocks.
    void render(float* output, std::size_t frames) noexcept;
private:
    void run();
    void status(std::string value);
    Ring ring;
    Reader reader;
    std::atomic<bool> enabled{false}, ready{false}, terminate{false}, hostActive{false}, realTime{false};
    std::atomic<double> sourceRate{48000.0};
    std::atomic<std::size_t> hostBlock{512};
    std::atomic<std::uint64_t> epoch{0}, configRevision{0}, connectedRevision{0};
    static_assert(std::atomic<double>::is_always_lock_free);
    static_assert(std::atomic<std::size_t>::is_always_lock_free);
    std::uint64_t renderedEpoch = 0; // render thread only
    mutable std::mutex infoMutex;
    std::string selectedId, statusText{"Looking for VB-CABLE..."};
    std::vector<Endpoint> endpoints;
    std::thread worker;
};
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace bridge {
struct Stereo { float l = 0, r = 0; };
inline float clean(float v) noexcept { return std::isfinite(v) ? v : 0.0f; }
inline float peak(Stereo s) noexcept { return std::max(std::abs(s.l), std::abs(s.r)); }
inline float dbGain(float db) noexcept { return db <= -60.0f ? 0.0f : std::pow(10.0f, db / 20.0f); }
inline Stereo mix(Stereo music, float voice, float musicGain, float voiceGain) noexcept {
    const auto v = clean(voice) * voiceGain;
    return { std::clamp(clean(music.l) * musicGain + v, -0.98f, 0.98f),
             std::clamp(clean(music.r) * musicGain + v, -0.98f, 0.98f) };
}

// One producer (host audio thread), one consumer (virtual-device callback).
// The consumer alone advances read position; the producer never overwrites unread data.
class Ring {
public:
    static constexpr std::size_t capacity = 32768;
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    bool push(Stereo s) noexcept {
        auto w = write.load(std::memory_order_relaxed);
        if (w - read.load(std::memory_order_acquire) >= capacity) return false;
        data[w & (capacity - 1)] = s;
        write.store(w + 1, std::memory_order_release);
        return true;
    }
    std::size_t available() const noexcept {
        return static_cast<std::size_t>(write.load(std::memory_order_acquire)
                                        - read.load(std::memory_order_relaxed));
    }
    Stereo peek(std::size_t relative) const noexcept {
        return data[(read.load(std::memory_order_relaxed) + relative) & (capacity - 1)];
    }
    void consume(std::size_t n) noexcept {
        read.store(read.load(std::memory_order_relaxed) + n, std::memory_order_release);
    }
    void discard() noexcept { consume(available()); }
private:
    std::array<Stereo, capacity> data{};
    alignas(64) std::atomic<std::uint64_t> write{0};
    alignas(64) std::atomic<std::uint64_t> read{0};
};

// Linear interpolation plus a small FIFO-depth correction handles both sample-rate
// differences and independent hardware clocks. On starvation, re-prime in silence.
class Reader {
public:
    void reset(Ring& ring) noexcept { ring.discard(); primed = false; fraction = 0; }
    void render(Ring& ring, float* out, std::size_t frames, double sourceRate,
                std::size_t hostBlock, double destinationRate = 48000.0) noexcept {
        std::fill_n(out, frames * 2, 0.0f);
        if (!(sourceRate >= 8000.0 && sourceRate <= 384000.0) || destinationRate <= 0) return;
        const auto base = sourceRate / destinationRate;
        const auto target = std::clamp<std::size_t>(
            std::max({static_cast<std::size_t>(sourceRate * .025),
                      hostBlock + static_cast<std::size_t>(frames * base),
                      static_cast<std::size_t>(2 * frames * base)}),
            32, Ring::capacity / 3);
        auto depth = ring.available();
        const auto high = std::min(Ring::capacity - 2, target + static_cast<std::size_t>(sourceRate * .070));
        if (depth > high) { ring.consume(depth - target); depth = target; fraction = 0; }
        if (!primed) {
            if (depth < target) return;
            primed = true;
        }
        const auto correction = std::clamp((static_cast<double>(depth) - target) / target * .003,
                                           -.005, .005);
        const auto step = base * (1.0 + correction);
        for (std::size_t i = 0; i < frames; ++i) {
            const auto advance = static_cast<std::size_t>(fraction + step);
            if (ring.available() < std::max<std::size_t>(2, advance)) {
                primed = false; fraction = 0; ring.discard(); break;
            }
            const auto a = ring.peek(0), b = ring.peek(1);
            out[i * 2] = a.l + static_cast<float>(fraction) * (b.l - a.l);
            out[i * 2 + 1] = a.r + static_cast<float>(fraction) * (b.r - a.r);
            fraction += step;
            ring.consume(advance);
            fraction -= static_cast<double>(advance);
        }
    }
private:
    bool primed = false;
    double fraction = 0;
};
}

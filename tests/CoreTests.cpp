// SPDX-License-Identifier: GPL-3.0-only
#include "AudioCore.h"
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>
using namespace bridge;
static void check(bool b, const char* message) { if (!b) { std::cerr << message << '\n'; std::exit(1); } }
static bool close(float a, float b) { return std::abs(a - b) < .0001f; }
int main() {
    auto m = mix({.8f, -.4f}, .2f, .5f, 1);
    check(close(m.l, .6f) && close(m.r, 0), "stereo music and centered mic mix");
    m = mix({5, -5}, 0, 1, 1);
    check(close(m.l,.98f) && close(m.r,-.98f), "clip protection");
    check(peak(mix({NAN, INFINITY}, NAN, 1, 1)) == 0, "non-finite sanitation");
    check(dbGain(-60) == 0 && close(dbGain(0), 1), "gain range");
    Ring ring;
    for (std::size_t i = 0; i < Ring::capacity; ++i) check(ring.push({float(i), -float(i)}), "write until full");
    check(!ring.push({0,0}), "overflow drops new sample");
    for (std::size_t i = 0; i < Ring::capacity; ++i) { check(close(ring.peek(0).l, float(i)), "ordering"); ring.consume(1); }
    check(ring.available() == 0, "empty after read");
    for (int i = 0; i < 500000; ++i) { check(ring.push({float(i),0}), "wrap write"); check(ring.peek(0).l == float(i), "wrap read"); ring.consume(1); }
    std::thread producer([&]{ for (int i = 0; i < 500000; ++i) while (!ring.push({float(i), -float(i)})) std::this_thread::yield(); });
    for (int i = 0; i < 500000; ++i) {
        while (ring.available() == 0) std::this_thread::yield();
        check(ring.peek(0).l == float(i) && ring.peek(0).r == -float(i), "concurrent SPSC ordering"); ring.consume(1);
    }
    producer.join();
    Reader reader; std::vector<float> out(480 * 2);
    reader.render(ring, out.data(), 480, 48000, 256);
    check(std::all_of(out.begin(), out.end(), [](float v){return v == 0;}), "empty renders silence");
    for (int i = 0; i < 1800; ++i) ring.push({.3f,-.4f});
    reader.render(ring, out.data(), 480, 44100, 256);
    for (std::size_t i = 0; i < out.size(); i += 2) check(close(out[i],.3f) && close(out[i+1],-.4f), "44.1 kHz conversion stereo");
    reader.reset(ring); check(ring.available() == 0, "discard on reset");
    for (double rate : {44100., 48000., 96000., 192000.}) {
        reader.reset(ring);
        for (int i = 0; i < static_cast<int>(rate * .04); ++i) ring.push({.25f,.5f});
        double remainder = 0;
        for (int block = 0; block < 2000; ++block) {
            remainder += rate / 100.0 * 1.00015; // +150 ppm clock mismatch
            const int samples = static_cast<int>(remainder); remainder -= samples;
            for (int i = 0; i < samples; ++i) check(ring.push({.25f,.5f}), "clock-drift no overflow");
            reader.render(ring, out.data(), 480, rate, 256);
            check(close(out.front(),.25f) && close(out.back(),.5f), "continuous signal during clock drift");
        }
    }
    reader.reset(ring);
    std::cout << "PASS: mix, clip guard, FIFO, concurrent FIFO, resampling, drift, silence and reset\n";
}

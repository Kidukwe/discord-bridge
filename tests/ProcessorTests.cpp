// SPDX-License-Identifier: GPL-3.0-only
#include "PluginProcessor.h"
#include <cstdlib>
#include <iostream>
#include <cstring>
#include <chrono>
#include <thread>
static void check(bool result, const char* detail) { if (!result) { std::cerr << detail << '\n'; std::exit(1); } }
int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;
    BridgeProcessor processor;
    check(processor.getLatencySamples() == 0, "zero host latency");
    check(processor.getBusCount(true) == 2 && processor.getBusCount(false) == 1, "two input buses, one output");
    auto layout = processor.getBusesLayout();
    layout.inputBuses.set(1, juce::AudioChannelSet::stereo());
    check(processor.setBusesLayout(layout), "stereo sidechain accepted");
    processor.prepareToPlay(48000, 512);
    juce::AudioBuffer<float> buffer(4, 512), before(4, 512);
    juce::MidiBuffer midi;
    for (int channel = 0; channel < 4; ++channel) for (int frame = 0; frame < 512; ++frame)
        buffer.setSample(channel, frame, float((channel + 1) * (frame % 53)) / 300.f);
    before.makeCopyOf(buffer);
    processor.processBlock(buffer, midi);
    for (int channel = 0; channel < 4; ++channel)
        check(std::memcmp(buffer.getReadPointer(channel), before.getReadPointer(channel), 512 * sizeof(float)) == 0, "bit-identical host buffer");
    check(processor.musicPeak.load() > 0.1f && processor.voicePeak.load() > 0.4f && processor.mixPeak.load() > 0.1f, "independent stereo/voice/mix meters");
    processor.transport.select("sample-endpoint-id"); processor.musicDb.store(-18.0f); processor.voiceDb.store(3.0f);
    juce::MemoryBlock state; processor.getStateInformation(state);
    BridgeProcessor restored; restored.transport.select("invalid-test-endpoint");
    restored.transport.enable(true); restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    check(restored.musicDb.load() == -18.0f && restored.voiceDb.load() == 3.0f, "saved gain settings");
    check(restored.transport.snapshot().selected == "sample-endpoint-id" && !restored.transport.isEnabled(), "saved endpoint and explicit re-enable");
    processor.releaseResources();
    auto mono = layout; mono.inputBuses.set(1, juce::AudioChannelSet::mono());
    check(processor.setBusesLayout(mono), "mono sidechain accepted");
    processor.prepareToPlay(44100, 256);
    juce::AudioBuffer<float> monoBuffer(3, 256); monoBuffer.clear();
    monoBuffer.setSample(2, 0, .75f); processor.processBlock(monoBuffer, midi);
    check(processor.voicePeak.load() == .75f && monoBuffer.getSample(0, 0) == 0 && monoBuffer.getSample(1, 0) == 0, "mono voice never enters host master");
    processor.releaseResources();
    auto disabled = layout; disabled.inputBuses.set(1, juce::AudioChannelSet::disabled());
    check(processor.setBusesLayout(disabled), "disabled sidechain accepted");
    processor.prepareToPlay(96000, 256);
    juce::AudioBuffer<float> stereo(2, 256); stereo.clear(); stereo.setSample(0, 0, .8f);
    processor.processBlock(stereo, midi);
    check(processor.voicePeak.load() == 0 && stereo.getSample(0, 0) == .8f, "music-only operation");
    processor.transport.select("invalid-test-endpoint"); processor.transport.enable(true);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    const auto begin = std::chrono::steady_clock::now();
    for (int i = 0; i < 10000; ++i) processor.processBlock(stereo, midi);
    check(std::chrono::steady_clock::now() - begin < std::chrono::seconds(5), "host continues without a cable");
    check(!processor.transport.sending() && stereo.getSample(0, 0) == .8f, "missing device cannot alter the master");
    processor.setNonRealtime(true); processor.processBlock(stereo, midi);
    check(!processor.transport.sending(), "offline processing does not transmit");
    processor.releaseResources(); processor.transport.enable(false);
    if (argc == 3 && std::strcmp(argv[1], "--snapshot") == 0) {
        processor.transport.select({});
        processor.musicDb.store(-12); processor.voiceDb.store(-3);
        processor.musicPeak.store(0); processor.voicePeak.store(0); processor.mixPeak.store(0);
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
        auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        juce::File file(juce::String::fromUTF8(argv[2]));
        juce::FileOutputStream stream(file);
        juce::PNGImageFormat png;
        check(stream.openedOk() && png.writeImageToStream(image, stream), "editor screenshot");
    }
    std::cout << "PASS: VST processor bus layouts, bit-identical pass-through, mic isolation, meters, saved state, missing endpoint, and offline gate\n";
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Transport.h"

class BridgeProcessor final : public juce::AudioProcessor {
public:
    BridgeProcessor();
    ~BridgeProcessor() override = default;
    const juce::String getName() const override { return "Discord Bridge"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    bridge::Transport transport;
    std::atomic<float> musicDb{-12.0f}, voiceDb{-3.0f};
    std::atomic<float> musicPeak{0}, voicePeak{0}, mixPeak{0};
    std::atomic<uint64_t> blockSerial{0};
private:
    float musicGain = bridge::dbGain(-12), voiceGain = bridge::dbGain(-3);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BridgeProcessor)
};

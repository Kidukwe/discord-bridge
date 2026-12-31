// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "PluginProcessor.h"

class BridgeEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit BridgeEditor(BridgeProcessor&);
    ~BridgeEditor() override { stopTimer(); }
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void updateDevices(const bridge::Snapshot&);
    void drawMeter(juce::Graphics&, juce::Rectangle<int>, const juce::String&, float);
    BridgeProcessor& bridgeProcessor;
    juce::ComboBox devices;
    juce::ToggleButton transmit{"Send to Discord"};
    juce::Slider music, voice;
    juce::Label deviceLabel, musicLabel, voiceLabel, statusLabel, hintLabel;
    std::vector<bridge::Endpoint> lastDevices;
    std::string lastSelected;
    bool firstRefresh = true;
    uint64_t serial = 0;
    int idleTicks = 0;
    float mp = 0, vp = 0, xp = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BridgeEditor)
};

// SPDX-License-Identifier: GPL-3.0-only
#include "PluginEditor.h"
namespace {
const juce::Colour background{0xff17202a}, panel{0xff263442}, textColor{0xffecf1f5}, accent{0xff57d6b3};
}
BridgeEditor::BridgeEditor(BridgeProcessor& p) : AudioProcessorEditor(p), bridgeProcessor(p) {
    auto label = [this](juce::Label& l, const juce::String& name) {
        l.setText(name, juce::dontSendNotification); l.setColour(juce::Label::textColourId, textColor);
        addAndMakeVisible(l);
    };
    label(deviceLabel, "Virtual cable (playback)");
    label(musicLabel, "Music to Discord"); label(voiceLabel, "Mic to Discord");
    label(statusLabel, "Looking for cable...");
    label(hintLabel, "Mic must enter the Mic sidechain. Use headphones.");
    hintLabel.setFont(juce::Font(13.0f));
    statusLabel.setFont(juce::Font(15.0f, juce::Font::bold));
    addAndMakeVisible(devices); addAndMakeVisible(transmit);
    devices.setColour(juce::ComboBox::backgroundColourId, panel);
    devices.setColour(juce::ComboBox::textColourId, textColor);
    transmit.setColour(juce::ToggleButton::textColourId, textColor);
    transmit.setColour(juce::ToggleButton::tickColourId, accent);
    transmit.onClick = [this] { bridgeProcessor.transport.enable(transmit.getToggleState()); };
    devices.onChange = [this] {
        const int index = devices.getSelectedId() - 2;
        if (devices.getSelectedId() == 1) bridgeProcessor.transport.select({});
        else if (index >= 0 && static_cast<std::size_t>(index) < lastDevices.size())
            bridgeProcessor.transport.select(lastDevices[static_cast<std::size_t>(index)].id);
    };
    auto setupSlider = [this](juce::Slider& slider, std::atomic<float>& value) {
        addAndMakeVisible(slider);
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 77, 24);
        slider.setRange(-60, 6, .5); slider.setTextValueSuffix(" dB");
        slider.setColour(juce::Slider::trackColourId, accent);
        slider.setValue(value.load(), juce::dontSendNotification);
        slider.onValueChange = [&slider, &value] { value.store(static_cast<float>(slider.getValue())); };
    };
    setupSlider(music, bridgeProcessor.musicDb); setupSlider(voice, bridgeProcessor.voiceDb);
    setSize(480, 322);
    timerCallback(); startTimerHz(20);
}
void BridgeEditor::resized() {
    deviceLabel.setBounds(18, 45, 250, 20); devices.setBounds(18, 68, getWidth() - 36, 30);
    transmit.setBounds(18, 106, 195, 30); statusLabel.setBounds(18, 140, getWidth() - 36, 24);
    musicLabel.setBounds(18, 174, 130, 28); music.setBounds(146, 174, getWidth() - 164, 28);
    voiceLabel.setBounds(18, 209, 130, 28); voice.setBounds(146, 209, getWidth() - 164, 28);
    hintLabel.setBounds(18, 289, getWidth() - 36, 24);
}
void BridgeEditor::paint(juce::Graphics& g) {
    g.fillAll(background); g.setColour(textColor); g.setFont(juce::Font(22.0f, juce::Font::bold));
    g.drawText("Discord Bridge", 18, 12, getWidth() - 36, 28, juce::Justification::centredLeft);
    drawMeter(g, {18, 245, 139, 37}, "MUSIC", mp);
    drawMeter(g, {170, 245, 139, 37}, "MIC", vp);
    drawMeter(g, {322, 245, 139, 37}, "MIX", xp);
}
void BridgeEditor::drawMeter(juce::Graphics& g, juce::Rectangle<int> rect, const juce::String& name, float value) {
    g.setFont(juce::Font(11.0f, juce::Font::bold)); g.setColour(textColor);
    g.drawText(name, rect.removeFromTop(17), juce::Justification::centredLeft);
    rect.removeFromBottom(4); g.setColour(panel); g.fillRoundedRectangle(rect.toFloat(), 3);
    const auto db = juce::Decibels::gainToDecibels(value, -60.0f);
    const auto level = std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
    g.setColour(value >= .97f ? juce::Colour{0xfff28f71} : accent);
    g.fillRoundedRectangle(rect.withWidth(juce::roundToInt(rect.getWidth() * level)).toFloat(), 3);
}
void BridgeEditor::updateDevices(const bridge::Snapshot& snapshot) {
    if (!firstRefresh && lastDevices == snapshot.endpoints && lastSelected == snapshot.selected) return;
    firstRefresh = false; lastDevices = snapshot.endpoints; lastSelected = snapshot.selected;
    devices.clear(juce::dontSendNotification); devices.addItem("Auto | VB-CABLE", 1);
    int selected = snapshot.selected.empty() ? 1 : 0;
    for (std::size_t i = 0; i < lastDevices.size(); ++i) {
        const auto id = static_cast<int>(i + 2);
        devices.addItem(juce::String::fromUTF8(lastDevices[i].name.c_str()), id);
        if (lastDevices[i].id == snapshot.selected) selected = id;
    }
    if (selected == 0) {
        selected = static_cast<int>(lastDevices.size() + 2);
        devices.addItem("Saved cable is unavailable", selected);
    }
    devices.setSelectedId(selected, juce::dontSendNotification);
}
void BridgeEditor::timerCallback() {
    const auto snapshot = bridgeProcessor.transport.snapshot(); updateDevices(snapshot);
    transmit.setToggleState(bridgeProcessor.transport.isEnabled(), juce::dontSendNotification);
    statusLabel.setText(juce::String::fromUTF8(snapshot.status.c_str()), juce::dontSendNotification);
    if (!music.isMouseButtonDown()) music.setValue(bridgeProcessor.musicDb.load(), juce::dontSendNotification);
    if (!voice.isMouseButtonDown()) voice.setValue(bridgeProcessor.voiceDb.load(), juce::dontSendNotification);
    const auto current = bridgeProcessor.blockSerial.load();
    if (serial != current) {
        idleTicks = 0; serial = current;
        mp = std::max(mp * .8f, bridgeProcessor.musicPeak.load());
        vp = std::max(vp * .8f, bridgeProcessor.voicePeak.load());
        xp = std::max(xp * .8f, bridgeProcessor.mixPeak.load());
    } else if (++idleTicks > 3) { mp *= .75f; vp *= .75f; xp *= .75f; }
    repaint();
}

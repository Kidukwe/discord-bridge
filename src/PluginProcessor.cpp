// SPDX-License-Identifier: GPL-3.0-only
#include "PluginProcessor.h"
#include "PluginEditor.h"

BridgeProcessor::BridgeProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Music", juce::AudioChannelSet::stereo(), true)
        .withInput("Mic sidechain", juce::AudioChannelSet::stereo(), true)
        .withOutput("Master", juce::AudioChannelSet::stereo(), true)) {}

bool BridgeProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
    if (layout.getMainInputChannelSet() != juce::AudioChannelSet::stereo() ||
        layout.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto voice = layout.getChannelSet(true, 1);
    return voice.isDisabled() || voice == juce::AudioChannelSet::mono() || voice == juce::AudioChannelSet::stereo();
}
void BridgeProcessor::prepareToPlay(double rate, int) {
    musicGain = bridge::dbGain(musicDb.load()); voiceGain = bridge::dbGain(voiceDb.load());
    transport.prepare(rate);
}
void BridgeProcessor::releaseResources() { transport.release(); }
void BridgeProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    const auto frames = buffer.getNumSamples();
    transport.setRealtime(!isNonRealtime(), static_cast<std::size_t>(frames));
    if (frames <= 0) return;
    auto music = getBusBuffer(buffer, true, 0);
    auto voice = getBusBuffer(buffer, true, 1);
    if (music.getNumChannels() != 2) return;
    auto* left = music.getReadPointer(0);
    auto* right = music.getReadPointer(1);
    const auto* micL = voice.getNumChannels() >= 1 ? voice.getReadPointer(0) : nullptr;
    const auto* micR = voice.getNumChannels() >= 2 ? voice.getReadPointer(1) : micL;
    const auto desiredMusic = bridge::dbGain(musicDb.load(std::memory_order_relaxed));
    const auto desiredVoice = bridge::dbGain(voiceDb.load(std::memory_order_relaxed));
    const auto musicStep = (desiredMusic - musicGain) / frames;
    const auto voiceStep = (desiredVoice - voiceGain) / frames;
    float mp = 0, vp = 0, xp = 0;
    const bool send = transport.sending();
    for (int i = 0; i < frames; ++i) {
        const bridge::Stereo song {bridge::clean(left[i]), bridge::clean(right[i])};
        const float mic = micL ? .5f * (bridge::clean(micL[i]) + bridge::clean(micR[i])) : 0.0f;
        musicGain += musicStep; voiceGain += voiceStep;
        const auto mixed = bridge::mix(song, mic, musicGain, voiceGain);
        mp = std::max(mp, bridge::peak(song)); vp = std::max(vp, std::abs(mic));
        xp = std::max(xp, bridge::peak(mixed));
        if (send) transport.push(mixed);
    }
    musicGain = desiredMusic; voiceGain = desiredVoice;
    musicPeak.store(mp); voicePeak.store(vp); mixPeak.store(xp); ++blockSerial;
    // JUCE maps the main input to the main output in-place. No samples are written,
    // no voice samples are added to the master, and no latency is reported to FL.
}
void BridgeProcessor::processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) {
    transport.setRealtime(false, 0);
}
juce::AudioProcessorEditor* BridgeProcessor::createEditor() { return new BridgeEditor(*this); }
void BridgeProcessor::getStateInformation(juce::MemoryBlock& destination) {
    juce::XmlElement xml("DISCORD_BRIDGE_STATE");
    xml.setAttribute("version", 1);
    xml.setAttribute("musicDb", musicDb.load());
    xml.setAttribute("voiceDb", voiceDb.load());
    xml.setAttribute("endpoint", juce::String::fromUTF8(transport.snapshot().selected.c_str()));
    copyXmlToBinary(xml, destination);
}
void BridgeProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size); xml && xml->hasTagName("DISCORD_BRIDGE_STATE")) {
        auto gain = [&xml](const char* name, float defaultValue) {
            const auto value = static_cast<float>(xml->getDoubleAttribute(name, defaultValue));
            return std::isfinite(value) ? std::clamp(value, -60.0f, 6.0f) : defaultValue;
        };
        transport.enable(false); // Always require an explicit click before broadcasting a reopened project.
        transport.select(xml->getStringAttribute("endpoint").toStdString());
        musicDb.store(gain("musicDb", -12)); voiceDb.store(gain("voiceDb", -3));
    }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BridgeProcessor(); }

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "FundamentParams.h"
#include "FundamentPresets.h"

class FundamentProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    FundamentProcessor();
    ~FundamentProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Fundament"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    int getNumPrograms() override { return (int) fundament::presets().size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void applyPreset (int index);
    int currentPreset = 0;

    // IR (wątek wiadomości)
    bool loadIR (int slot, const juce::File& file);
    void clearIR (int slot);
    juce::String getIRName (int slot) const { return irFile[slot & 1].existsAsFile() ? irFile[slot & 1].getFileNameWithoutExtension() : juce::String(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void refreshPathIRs (bool force);

    fundament::Engine engine;
    std::vector<std::atomic<float>*> raw;
    juce::AudioBuffer<float> mono;
    int maxBlock = 512;
    bool prepared = false;

    juce::AudioFormatManager formats;
    juce::File irFile[2];
    juce::AudioBuffer<float> irData[2];
    double irRate[2] { 48000, 48000 };
    bool irValid[2] { false, false };
    int loadedForPath[2] { -1, -1 };   // który slot IR siedzi w torze czystym / brudnym
    int irVersion[2] { 0, 0 }, loadedVersion[2] { -1, -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FundamentProcessor)
};

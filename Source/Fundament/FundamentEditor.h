#pragma once

#include "FundamentProcessor.h"
#include <map>

class FundamentEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FundamentEditor (FundamentProcessor&);
    ~FundamentEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateHint();
    void chooseIR (int slot);

    struct Look : juce::LookAndFeel_V4
    {
        Look();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    };

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    struct Section { juce::String title; juce::Rectangle<int> area; };

    Knob* knob (const char* id);
    Choice* choice (const char* id);

    FundamentProcessor& proc;
    Look look;
    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<Choice>> choices;
    std::vector<Section> sections;

    juce::ComboBox presetBox;
    juce::Label hint;
    juce::TextButton irLoad[2], irClear[2];
    juce::Label irName[2];
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastFolder;
    int lastPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FundamentEditor)
};

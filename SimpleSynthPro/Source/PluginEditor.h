#pragma once

#include "PluginProcessor.h"

// Scrollable panel that builds one control per parameter, grouped like Params.h
class ParamPanel : public juce::Component
{
public:
    explicit ParamPanel (juce::AudioProcessorValueTreeState& state);

    // Lays everything out for the given width and returns the needed height
    int layoutFor (int width);
    void paint (juce::Graphics& g) override;

private:
    struct Group
    {
        juce::String name;
        std::vector<int> items; // indices into the parameter table
        juce::Rectangle<int> area;
    };

    // Components are declared before the attachments so that the attachments
    // are destroyed first.
    std::vector<std::unique_ptr<juce::Label>> labels;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAtt;

    std::vector<Group> groups;
};

class SimpleSynthEditor : public juce::AudioProcessorEditor
{
public:
    explicit SimpleSynthEditor (SimpleSynthProcessor&);
    ~SimpleSynthEditor() override;

    void resized() override;

private:
    juce::LookAndFeel_V4 laf;
    ParamPanel panel;
    juce::Viewport viewport;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleSynthEditor)
};

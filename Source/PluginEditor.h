#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "../MNKit/MNKit.h"

class ClaveEditor : public juce::AudioProcessorEditor,
                    private juce::Timer
{
public:
    explicit ClaveEditor (ClaveProcessor&);
    ~ClaveEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintKeyPanel (juce::Graphics&, juce::Rectangle<int>);
    void paintSidePanel (juce::Graphics&, juce::Rectangle<int>);
    void paintNotesPanel (juce::Graphics&, juce::Rectangle<int>);
    void paintKeyboard (juce::Graphics&, juce::Rectangle<float>, int tonic, const std::array<int, 12>& mask,
                        const std::array<int, 12>& rest);

    mn::LookAndFeel lnf;
    ClaveProcessor& proc;

    juce::ComboBox memoryBox, scaleBox;
    juce::ToggleButton holdButton { "TRAVAR" };
    juce::TextButton resetButton { "ZERAR" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> memoryAtt, scaleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> holdAtt;

    juce::Rectangle<int> keyPanel, sidePanel, notesPanel, memoryCaption;

    int tonic = -1, altTonic = -1;
    bool minor = false, altMinor = false;
    float confidence = 0, tuning = 0, activity = 0;
    std::array<float, 12> chroma {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClaveEditor)
};

#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace soc {

class PluginEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit PluginEditor(StreamOfConsonanceProcessor&);
    ~PluginEditor() override;
    void resized() override;
    void timerCallback() override;

private:
    StreamOfConsonanceProcessor& proc;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    juce::ComboBox pitchModeBox, rateBox;
    juce::Slider startNoteSlider, startFreqSlider, consonanceSlider, sigmaSlider;
    juce::TextButton restartButton{"Restart"};
    std::unique_ptr<ComboAtt> pitchModeAtt, rateAtt;
    std::unique_ptr<SliderAtt> startNoteAtt, startFreqAtt, consonanceAtt, sigmaAtt;
    std::unique_ptr<ButtonAtt> restartAtt;
    juce::Label modeLabel, rateLabel, startNoteLabel, startFreqLabel, consonanceLabel, sigmaLabel;
    juce::Label realisedLabel, underrunLabel, pendingLabel;
};

}  // namespace soc

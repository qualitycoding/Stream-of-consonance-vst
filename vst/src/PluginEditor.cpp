#include "PluginEditor.h"

namespace soc {

static juce::String midiNoteName(int n) {
    static const char* names[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    return juce::String(names[((n % 12) + 12) % 12]) + juce::String(n / 12 - 1);
}

PluginEditor::PluginEditor(StreamOfConsonanceProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    auto& apvts = proc.apvts;
    addAndMakeVisible(pitchModeBox); addAndMakeVisible(rateBox);
    for (auto* s : {&startNoteSlider, &startFreqSlider, &consonanceSlider, &sigmaSlider}) addAndMakeVisible(*s);
    addAndMakeVisible(restartButton);
    for (auto* l : {&modeLabel, &rateLabel, &startNoteLabel, &startFreqLabel, &consonanceLabel, &sigmaLabel,
                    &realisedLabel, &underrunLabel, &pendingLabel}) addAndMakeVisible(*l);

    pitchModeBox.addItemList({"Note", "Frequency"}, 1);
    rateBox.addItemList({"1/1", "1/2", "1/4", "1/8", "1/16"}, 1);
    startNoteSlider.textFromValueFunction = [](double v) { return midiNoteName(static_cast<int>(v)); };
    startFreqSlider.textFromValueFunction = [](double v) { return juce::String(v, 1) + " Hz"; };

    modeLabel.setText("Pitch Mode", juce::dontSendNotification);
    rateLabel.setText("Rate", juce::dontSendNotification);
    startNoteLabel.setText("Start Note", juce::dontSendNotification);
    startFreqLabel.setText("Start Frequency", juce::dontSendNotification);
    consonanceLabel.setText("Consonance", juce::dontSendNotification);
    sigmaLabel.setText("Sigma", juce::dontSendNotification);

    pitchModeAtt = std::make_unique<ComboAtt>(apvts, StreamOfConsonanceProcessor::kPitchModeId, pitchModeBox);
    rateAtt = std::make_unique<ComboAtt>(apvts, StreamOfConsonanceProcessor::kRateId, rateBox);
    startNoteAtt = std::make_unique<SliderAtt>(apvts, StreamOfConsonanceProcessor::kStartNoteId, startNoteSlider);
    startFreqAtt = std::make_unique<SliderAtt>(apvts, StreamOfConsonanceProcessor::kStartFreqId, startFreqSlider);
    consonanceAtt = std::make_unique<SliderAtt>(apvts, StreamOfConsonanceProcessor::kConsonanceId, consonanceSlider);
    sigmaAtt = std::make_unique<SliderAtt>(apvts, StreamOfConsonanceProcessor::kSigmaId, sigmaSlider);
    restartAtt = std::make_unique<ButtonAtt>(apvts, StreamOfConsonanceProcessor::kRestartId, restartButton);

    setSize(520, 440);
    timerCallback();
    startTimerHz(10);
}

PluginEditor::~PluginEditor() { stopTimer(); }

void PluginEditor::resized() {
    auto area = getLocalBounds().reduced(12);
    auto row = [&]() { return area.removeFromTop(36).withTrimmedBottom(4); };
    modeLabel.setBounds(row().removeFromLeft(140));
    pitchModeBox.setBounds(area.removeFromTop(0));  // placed below via explicit rows
    // Simple two-column grid
    area = getLocalBounds().reduced(12);
    auto placeRow = [&](juce::Label& l, juce::Component& c) {
        auto r = area.removeFromTop(36).withTrimmedBottom(4);
        l.setBounds(r.removeFromLeft(150));
        c.setBounds(r);
    };
    placeRow(modeLabel, pitchModeBox);
    placeRow(startNoteLabel, startNoteSlider);
    placeRow(startFreqLabel, startFreqSlider);
    placeRow(consonanceLabel, consonanceSlider);
    placeRow(sigmaLabel, sigmaSlider);
    placeRow(rateLabel, rateBox);
    restartButton.setBounds(area.removeFromTop(32));
    area.removeFromTop(6);
    realisedLabel.setBounds(area.removeFromTop(24));
    underrunLabel.setBounds(area.removeFromTop(24));
    pendingLabel.setBounds(area.removeFromTop(24));
}

void PluginEditor::timerCallback() {
    const int mode = static_cast<int>(proc.apvts.getRawParameterValue(StreamOfConsonanceProcessor::kPitchModeId)->load());
    startNoteSlider.setEnabled(mode == 0);
    startFreqSlider.setEnabled(mode == 1);
    realisedLabel.setText("Realised consonance: " + juce::String(proc.getRealisedConsonance(), 3), juce::dontSendNotification);
    underrunLabel.setText("Underruns: " + juce::String(proc.getUnderrunCount()), juce::dontSendNotification);
    pendingLabel.setText(proc.isStartChangePending() ? "Start change pending next restart" : juce::String(),
                         juce::dontSendNotification);
}

}  // namespace soc

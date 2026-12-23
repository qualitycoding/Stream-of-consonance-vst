#pragma once
#include "soc_core.h"
#include "SynthVoice.h"
#include "MpeOutput.h"
#include "GeneratorThread.h"
#include <atomic>
#include <juce_audio_utils/juce_audio_utils.h>

namespace soc {

class StreamOfConsonanceProcessor : public juce::AudioProcessor {
public:
    static constexpr const char* kPitchModeId = "pitchMode";
    static constexpr const char* kStartNoteId = "startNote";
    static constexpr const char* kStartFreqId = "startFreq";
    static constexpr const char* kConsonanceId = "consonance";
    static constexpr const char* kSigmaId = "sigma";
    static constexpr const char* kRateId = "rate";
    static constexpr const char* kSeedId = "seed";
    static constexpr const char* kRestartId = "restart";

    StreamOfConsonanceProcessor();
    ~StreamOfConsonanceProcessor() override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Stream-of-Consonance"; }
    double getTailLengthSeconds() const override { return 2.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Editor / test accessors
    juce::AudioProcessorValueTreeState apvts;
    double getRealisedConsonance() const { return generator_.lastRealisedConsonance.load(); }
    int getUnderrunCount() const { return underrunCount_.load(); }
    int getActiveCandidateCount() const { return generator_.lastCandidateCount.load(); }
    int getGeneratorModeIsStandard() const { return generator_.lastModeStandard.load(); }
    bool isStartChangePending() const { return startPending_.load(); }
    void restartStreamNow();
    double getLastTriggeredHz() const { return lastTriggeredHz_.load(); }
    double getLatchedStartCents() const { return lastLatchedStartCents_.load(); }
    std::int64_t getNotesTriggered() const { return notesTriggered_.load(); }
    double getGeneratorBusyFraction() const { return generator_.busyFraction(); }

private:
    GeneratorThread generator_;
    std::atomic<double> lastTriggeredHz_{220.0}, lastLatchedStartCents_{0.0};
    std::atomic<std::int64_t> notesTriggered_{0};
    std::vector<float> monoScratch_;
    double lastPpq_ = 0.0, streamAnchorPpq_ = 0.0, prevRestartParam_ = 0.0;
    MpeOutput mpe_;
    SynthVoice synth_;
    std::atomic<int> underrunCount_{0};
    std::atomic<bool> startPending_{false};
    std::atomic<bool> restartFlag_{false};
    double lastPublishedParamVal_ = -100.0;   // audio-thread only (automation smoothness check)
    double sr_ = 44100.0;
    bool prevPlaying_ = false;
    std::int64_t nextPublishSeq_ = 0;
    std::int64_t nextConsumeSeq_ = 0;
    double streamAnchorSample_ = 0.0;         // global sample at stream anchor (elapsed musical clock derived from ppq)
    double lastSampleGlobal_ = 0.0;
    double lastNoteDurSec_ = 0.5;
    double lastStartNote_ = 57.0, lastStartFreq_ = 220.0;
    int lastPitchMode_ = 0;
    double lastFreqHz_ = 220.0;
    bool mpeSetupSent_ = false;
    double lastTargetApplied_ = 1.6;          // smoothed within block for offline determinism
};

}  // namespace soc

#pragma once
#include "soc_core.h"
#include <cstdint>
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

namespace soc {

struct RawMidiEvent { int sampleOffset; std::uint8_t status, d1, d2; };

class MpeOutput {
public:
    void prepare(double sr = 44100.0);
    void noteOn(double freqHz, int sampleOffset, double sustainSec, bool standardMode);
    void advanceBlock(int numSamples, double sampleRate);   // auto note-off on member channels when notes end
    void releaseAll(int sampleOffset);
    void drainTo(juce::MidiBuffer& dest, bool includeSetup);

    const std::vector<RawMidiEvent>& setupEvents() const { return setup_; }
    std::uint64_t standardBendViolations() const { return standardBendViolations_; }

private:
    std::vector<RawMidiEvent> setup_, block_;
    bool memberActive_[15] = {};
    int memberSamplesLeft_[15] = {};
    int nextMember_ = 0;
    int memberNote_[15] = {};
    double sr_ = 44100.0;
    std::uint64_t standardBendViolations_ = 0;
};

}  // namespace soc

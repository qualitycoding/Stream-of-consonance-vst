#include "MpeOutput.h"

namespace soc {

void MpeOutput::prepare(double sr) {
    sr_ = sr > 0 ? sr : 44100.0;
    setup_.clear(); block_.clear();
    setup_.reserve(32); block_.reserve(8192);
    for (int i = 0; i < 15; ++i) { memberActive_[i] = false; memberSamplesLeft_[i] = 0; }
    nextMember_ = 0;
    auto rpn = [&](int msbParam, int lsbParam, int valMsb, int valLsb) {
        setup_.push_back({0, 0xB0, 101, static_cast<std::uint8_t>(msbParam)});
        setup_.push_back({0, 0xB0, 100, static_cast<std::uint8_t>(lsbParam)});
        setup_.push_back({0, 0xB0, 6, static_cast<std::uint8_t>(valMsb)});
        setup_.push_back({0, 0xB0, 38, static_cast<std::uint8_t>(valLsb)});
    };
    rpn(0, 6, 15, 0);
    rpn(0, 0, 2, 0);
    setup_.push_back({0, 0xB0, 101, 127});
    setup_.push_back({0, 0xB0, 100, 127});
}

void MpeOutput::noteOn(double freqHz, int sampleOffset, double sustainSec, bool standardMode) {
    int chosen = -1;
    for (int n = 0; n < 15; ++n) {
        const int idx = (nextMember_ + n) % 15;
        if (!memberActive_[idx]) { chosen = idx; break; }
    }
    if (chosen < 0) chosen = nextMember_;
    memberActive_[chosen] = true;
    memberSamplesLeft_[chosen] = static_cast<int>(sustainSec * sr_);
    memberNote_[chosen] = 0;
    nextMember_ = (chosen + 1) % 15;
    const MpeNote m = encodeMpe(freqHz, chosen + 2, 2.0);
    memberNote_[chosen] = m.noteNumber;
    if (standardMode && m.pitchBend14 != 8192) ++standardBendViolations_;
    const int ch0 = chosen + 1;
    block_.push_back({sampleOffset, static_cast<std::uint8_t>(0xE0 | ch0),
                     static_cast<std::uint8_t>(m.pitchBend14 & 0x7F),
                     static_cast<std::uint8_t>((m.pitchBend14 >> 7) & 0x7F)});
    block_.push_back({sampleOffset, static_cast<std::uint8_t>(0x90 | ch0),
                     static_cast<std::uint8_t>(m.noteNumber), 100});
}

void MpeOutput::advanceBlock(int numSamples, double sampleRate) {
    for (int i = 0; i < 15; ++i) {
        if (!memberActive_[i]) continue;
        // Recompute remaining in samples from elapsed blocks (sampleRate-aware)
        memberSamplesLeft_[i] -= numSamples;
        if (memberSamplesLeft_[i] <= 0) {
            const int ch0 = i + 1;
            block_.push_back({numSamples - 1, static_cast<std::uint8_t>(0x80 | ch0), static_cast<std::uint8_t>(memberNote_[i]), 0});
            memberActive_[i] = false; memberSamplesLeft_[i] = 0;
        }
    }
    (void)sampleRate;
}

void MpeOutput::releaseAll(int sampleOffset) {
    for (int i = 0; i < 15; ++i) {
        if (memberActive_[i]) {
            block_.push_back({sampleOffset, static_cast<std::uint8_t>(0xB0 | (i + 1)), 123, 0});
            memberActive_[i] = false; memberSamplesLeft_[i] = 0;
        }
    }
}

void MpeOutput::drainTo(juce::MidiBuffer& dest, bool includeSetup) {
    auto push = [&](const RawMidiEvent& e) {
        dest.addEvent(juce::MidiMessage(e.status, e.d1, e.d2), e.sampleOffset);
    };
    if (includeSetup) for (const auto& e : setup_) push(e);
    for (const auto& e : block_) push(e);
    block_.clear();
}

}  // namespace soc

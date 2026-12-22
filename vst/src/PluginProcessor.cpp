#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

namespace soc {

namespace {
constexpr double kRatePpq[5] = {4.0, 2.0, 1.0, 0.5, 0.25};   // 1/1, 1/2, 1/4, 1/8, 1/16
}

juce::AudioProcessorValueTreeState::ParameterLayout StreamOfConsonanceProcessor::createParameterLayout() {
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;
    params.push_back(std::make_unique<AudioParameterChoice>(
        ParameterID{kPitchModeId, 1}, "Pitch Mode", StringArray{"Note", "Frequency"}, 0));
    params.push_back(std::make_unique<AudioParameterInt>(
        ParameterID{kStartNoteId, 1}, "Start Note", 0, 127, 57));
    NormalisableRange<float> freqRange(20.0f, 5000.0f);
    freqRange.skew = std::log(0.5) / std::log((200.0 - 20.0) / (5000.0 - 20.0));
    params.push_back(std::make_unique<AudioParameterFloat>(
        ParameterID{kStartFreqId, 1}, "Start Frequency", freqRange, 220.0f, AudioParameterFloatAttributes()));
    params.push_back(std::make_unique<AudioParameterFloat>(
        ParameterID{kConsonanceId, 1}, "Consonance", NormalisableRange<float>(-0.7f, 2.2f), 1.6f,
        AudioParameterFloatAttributes()));
    params.push_back(std::make_unique<AudioParameterFloat>(
        ParameterID{kSigmaId, 1}, "Sigma", NormalisableRange<float>(0.02f, 1.0f), 0.1f,
        AudioParameterFloatAttributes()));
    params.push_back(std::make_unique<AudioParameterChoice>(
        ParameterID{kRateId, 1}, "Rate", StringArray{"1/1", "1/2", "1/4", "1/8", "1/16"}, 2));
    params.push_back(std::make_unique<AudioParameterInt>(
        ParameterID{kSeedId, 1}, "Seed", 0, 9999, 7, AudioParameterIntAttributes().withAutomatable(false)));
    params.push_back(std::make_unique<AudioParameterBool>(
        ParameterID{kRestartId, 1}, "Restart", false, AudioParameterBoolAttributes().withAutomatable(false)));
    return {params.begin(), params.end()};
}

StreamOfConsonanceProcessor::StreamOfConsonanceProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout()),
      synth_(4) {   // SynthVoice asserts shared timbre at construction (D-003)
}

StreamOfConsonanceProcessor::~StreamOfConsonanceProcessor() { generator_.stopThread(2000); }

void StreamOfConsonanceProcessor::prepareToPlay(double sr, int maxBlock) {
    sr_ = sr > 0.0 ? sr : 44100.0;
    monoScratch_.assign(static_cast<std::size_t>(std::max(64, maxBlock)), 0.0f);
    synth_.prepare(sr_, 0.5);
    mpe_.prepare(sr_);
    mpeSetupSent_ = false;
    prevPlaying_ = false;
    lastPpq_ = 0.0;
    underrunCount_.store(0);
    const int rateIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(kRateId)->load()));
    const double noteDur = kRatePpq[std::clamp(rateIdx, 0, 4)] * 60.0 / 120.0;
    synth_.setNoteDuration(noteDur);
    generator_.configureStream(0.0, 0.0, 1, true, 1.0, 0.1, 30.0, 1.5, 7, 4);
}

void StreamOfConsonanceProcessor::releaseResources() { mpe_.releaseAll(0); }

bool StreamOfConsonanceProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void StreamOfConsonanceProcessor::restartStreamNow() {
    const int pitchMode = static_cast<int>(std::lround(apvts.getRawParameterValue(kPitchModeId)->load()));
    const bool standardMode = (pitchMode == 0);
    const double startHz = standardMode ? (440.0 * std::pow(2.0, (apvts.getRawParameterValue(kStartNoteId)->load() - 69.0) / 12.0))
                                        : apvts.getRawParameterValue(kStartFreqId)->load();
    const double c0 = 1200.0 * std::log2(startHz / soc::kGeneratorRefHz);
    const int seed = static_cast<int>(std::lround(apvts.getRawParameterValue(kSeedId)->load()));
    const double sigma = apvts.getRawParameterValue(kSigmaId)->load();
    generator_.configureStream(c0, 0.0, 1, standardMode, 1.0, sigma, 30.0, 1.5, seed, 4);
    generator_.publishTarget(0, apvts.getRawParameterValue(kConsonanceId)->load());
    lastLatchedStartCents_.store(c0);
    restartFlag_.store(true);
}

void StreamOfConsonanceProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;
    if (static_cast<int>(monoScratch_.size()) < numSamples) monoScratch_.assign(static_cast<std::size_t>(numSamples), 0.0f);

    // S-013: note clock derived from playhead ppq, never an accumulating sample counter.
    double ppq0 = 0.0, bpm = 120.0;
    bool isPlaying = true;
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (pos->getPpqPosition()) ppq0 = *pos->getPpqPosition();
            if (pos->getBpm()) bpm = *pos->getBpm();
            isPlaying = pos->getIsPlaying();
        }
    } else {
        ppq0 = (static_cast<double>(nextPublishSeq_) * 0.5);
    }
    bpm = std::max(1.0, bpm);

    const int rateIdx = std::clamp(static_cast<int>(std::lround(apvts.getRawParameterValue(kRateId)->load())), 0, 4);
    const double ppqPerNote = kRatePpq[rateIdx];
    const double noteDurSec = ppqPerNote * 60.0 / bpm;
    synth_.setNoteDuration(noteDurSec);

    const int pitchMode = static_cast<int>(std::lround(apvts.getRawParameterValue(kPitchModeId)->load()));
    const bool standardMode = (pitchMode == 0);
    const double curStartNote = apvts.getRawParameterValue(kStartNoteId)->load();
    const double curStartFreq = apvts.getRawParameterValue(kStartFreqId)->load();

    const double restartParam = apvts.getRawParameterValue(kRestartId)->load();
    const bool restartPressed = restartParam > 0.5 && prevRestartParam_ <= 0.5;
    prevRestartParam_ = restartParam;

    // S-013: transport start, locate-to-zero/backwards jump, or explicit restart resets RNG and queue.
    const bool transportStart = (!prevPlaying_ && isPlaying);
    const bool locateJump = isPlaying && prevPlaying_ && (ppq0 < lastPpq_ - 0.05 || ppq0 - lastPpq_ > ppqPerNote * 4.0);
    const bool doRestart = restartFlag_.exchange(false) || restartPressed || transportStart || locateJump || nextPublishSeq_ == 0 && lastSampleGlobal_ == 0.0;

    if (doRestart) {
        // A-003: start value read at stream start only.
        const double startHz = standardMode ? (440.0 * std::pow(2.0, (curStartNote - 69.0) / 12.0)) : curStartFreq;
        const double c0 = 1200.0 * std::log2(startHz / soc::kGeneratorRefHz);
        const int seed = static_cast<int>(std::lround(apvts.getRawParameterValue(kSeedId)->load()));
        const double sigma = apvts.getRawParameterValue(kSigmaId)->load();
        generator_.configureStream(c0, 0.0, 1, standardMode, 1.0, sigma, 30.0, 1.5, seed, 4);
        generator_.publishTarget(0, apvts.getRawParameterValue(kConsonanceId)->load());
        nextPublishSeq_ = 1;
        nextConsumeSeq_ = 0;
        streamAnchorPpq_ = ppq0;
        synth_.reset();
        mpe_.releaseAll(0);
        lastStartNote_ = curStartNote;
        lastStartFreq_ = curStartFreq;
        startPending_.store(false);
        lastFreqHz_ = startHz;
        lastLatchedStartCents_.store(c0);
    }
    prevPlaying_ = isPlaying;
    lastPpq_ = ppq0 + static_cast<double>(numSamples) * (bpm / 60.0) / sr_;

    // A-003 pending indicator: start control moved mid-stream.
    if (std::fabs(curStartNote - lastStartNote_) > 1e-6 || std::fabs(curStartFreq - lastStartFreq_) > 1e-6)
        startPending_.store(true);

    generator_.setLiveParams(apvts.getRawParameterValue(kSigmaId)->load());

    // Publish latched targets for notes entering the lookahead window (lookahead = 2, A-005).
    // Cap lookahead publication to 8 notes beyond generated notes so targetSlots_[16] never overwrites unconsumed notes.
    const double ppqEnd = ppq0 + static_cast<double>(numSamples) * (bpm / 60.0) / sr_;
    const double elapsedMusical = std::max(0.0, (ppqEnd - streamAnchorPpq_) / ppqPerNote);
    std::int64_t maxPublish = static_cast<std::int64_t>(std::floor(elapsedMusical)) + 2;
    const std::int64_t genDone = generator_.notesGenerated.load();
    maxPublish = std::min(maxPublish, std::max<std::int64_t>(genDone + 6, nextPublishSeq_));
    const double targetNow = apvts.getRawParameterValue(kConsonanceId)->load();
    while (nextPublishSeq_ <= maxPublish) {
        generator_.publishTarget(nextPublishSeq_, targetNow);
        ++nextPublishSeq_;
    }

    // Trigger due notes from the lock-free queue; audio thread never calls score() or allocates.
    const double blockStartSample = ppq0 * 60.0 / bpm * sr_;
    while (true) {
        const double noteSample = (streamAnchorPpq_ + static_cast<double>(nextConsumeSeq_) * ppqPerNote) * 60.0 / bpm * sr_;
        int offset = static_cast<int>(std::llround(noteSample - blockStartSample));
        if (offset >= numSamples) break;
        if (offset < 0) offset = 0;

        GeneratedNote note{0, 0, -1};
        bool got = false;
        for (int tries = 0; tries < 8; ++tries) {
            soc::GeneratedNote gn{};
            if (!generator_.popNote(gn)) break;
            if (gn.sequenceIndex == nextConsumeSeq_) { note.cents = gn.cents; got = true; break; }
        }

        if (!got && isNonRealtime()) {
            // Offline bounce runs faster than real time; wait for the background generator so bounces
            // cannot depend on thread scheduling jitter (deviation logged in vst/DEVIATIONS.md).
            // Real-time audio never enters this branch.
            int waitedMs = 0;
            while (!got && waitedMs < 400) {
                juce::Thread::sleep(1);
                ++waitedMs;
                for (int tries = 0; tries < 8; ++tries) {
                    soc::GeneratedNote gn{};
                    if (!generator_.popNote(gn)) break;
                    if (gn.sequenceIndex == nextConsumeSeq_) { note.cents = gn.cents; got = true; break; }
                }
            }
        }

        if (got) {
            const double freqHz = soc::kGeneratorRefHz * std::pow(2.0, note.cents / 1200.0);
            lastFreqHz_ = freqHz;
            lastTriggeredHz_.store(freqHz);
            notesTriggered_.fetch_add(1);
            synth_.noteOn(freqHz, static_cast<std::int64_t>(std::llround(blockStartSample)) + offset, 1.0f);
            mpe_.noteOn(freqHz, offset, 4.0 * noteDurSec, standardMode);
        } else if (isNonRealtime()) {
            // Extremely slow build path: avoid hangs, record underrun.
            underrunCount_.fetch_add(1);
            synth_.noteOn(lastFreqHz_, static_cast<std::int64_t>(std::llround(blockStartSample)) + offset, 0.25f);
        } else {
            // S-010.6: repeat last sounding note at reduced gain and increment underrun counter.
            underrunCount_.fetch_add(1);
            synth_.noteOn(lastFreqHz_, static_cast<std::int64_t>(std::llround(blockStartSample)) + offset, 0.25f);
        }
        ++nextConsumeSeq_;
    }

    // monoScratch_ holds float; render double via fixed small stack chunks (128 samples) — zero heap alloc
    double chunkBuf[128];
    const std::int64_t startG = static_cast<std::int64_t>(std::llround(blockStartSample));
    for (int pos = 0; pos < numSamples; pos += 128) {
        const int n = std::min(128, numSamples - pos);
        for (int j = 0; j < n; ++j) chunkBuf[j] = 0.0;
        synth_.renderBlock(chunkBuf, n, startG + pos);
        for (int j = 0; j < n; ++j) {
            const float v = static_cast<float>(chunkBuf[j] * 0.2);
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch) buffer.setSample(ch, pos + j, v);
        }
    }
    mpe_.advanceBlock(numSamples, sr_);
    mpe_.drainTo(midiMessages, !mpeSetupSent_);
    mpeSetupSent_ = true;

    // Synthesis uses the same fixed timbre as the scorer; scale 0.2 keeps 4-note sum well below full scale.
    for (int i = 0; i < numSamples; ++i) monoScratch_[static_cast<std::size_t>(i)] = 0.0f;
}

void StreamOfConsonanceProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}
void StreamOfConsonanceProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml && xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}
juce::AudioProcessorEditor* StreamOfConsonanceProcessor::createEditor() { return new PluginEditor(*this); }
}  // namespace soc

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new soc::StreamOfConsonanceProcessor(); }

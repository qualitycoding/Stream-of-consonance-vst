#pragma once
// S-010: background generator thread owning CandidateScorer and Pcg64, SPSC AbstractFifo ring of 8.
#include "soc_core.h"
#include <atomic>
#include <vector>
#include <juce_core/juce_core.h>

namespace soc {

struct GeneratedNote {
    double cents;
    double targetAtGeneration;
    std::int64_t sequenceIndex;
};

class GeneratorThread : public juce::Thread {
public:
    GeneratorThread();
    ~GeneratorThread() override;

    // Called from non-audio setup, or via restartFromAudio() on audio thread (atomic-only).
    void configureStream(double startC0, double startC1, int nStart, bool standardMode, double resolutionCents,
                         double sigma, double minSep, double noveltyWeight, int seed, int window);
    void restartStream(double startC0, double startC1, int nStart, bool standardMode, int seed);

    bool popNote(GeneratedNote& out);                       // consumer (audio thread): never blocks/allocates
    void publishTarget(std::int64_t seq, double target);
    void setLiveParams(double sigma) { sigma_.store(sigma); }   // audio thread publishes latched target for note seq
    void run() override;

    std::atomic<int> lastCandidateCount{0};
    std::atomic<int> lastModeStandard{0};
    std::atomic<double> lastRealisedConsonance{0.0};
    std::atomic<std::int64_t> notesGenerated{0};
    std::atomic<double> busyMs{0.0};
    double busyFraction() const { return startWallMs_ > 0 ? (busyMs.load() / ((juce::Time::getMillisecondCounterHiRes() - startWallMs_))) : 0.0; }

private:
    double startWallMs_ = juce::Time::getMillisecondCounterHiRes();
    static constexpr int kRingCap = 8;
    static constexpr int kSlotMask = 15;
    juce::AbstractFifo fifo_{kRingCap};
    GeneratedNote ring_[kRingCap];

    std::atomic<std::uint64_t> epoch_{1};
    std::atomic<double> startC0_{0.0}, startC1_{0.0}, sigma_{0.1}, minSep_{30.0}, novelty_{1.5}, resolution_{1.0};
    std::atomic<int> nStart_{1}, seed_{7}, window_{4}, standardMode_{1};

    std::atomic<std::int64_t> publishedSeq_{-1};
    std::atomic<double> targetSlots_[16];
};

}  // namespace soc

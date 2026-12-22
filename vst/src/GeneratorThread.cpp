#include "GeneratorThread.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace soc {

GeneratorThread::GeneratorThread() : juce::Thread("SocGenerator") {
    for (auto& a : targetSlots_) a.store(0.0, std::memory_order_relaxed);
    startThread(juce::Thread::Priority::normal);
}

GeneratorThread::~GeneratorThread() { stopThread(5000); }

void GeneratorThread::configureStream(double c0, double c1, int nStart, bool standardMode, double resolutionCents,
                                      double sigma, double minSep, double noveltyWeight, int seed, int window) {
    startC0_.store(c0); startC1_.store(c1); nStart_.store(nStart);
    standardMode_.store(standardMode ? 1 : 0); resolution_.store(resolutionCents);
    sigma_.store(sigma); minSep_.store(minSep); novelty_.store(noveltyWeight);
    seed_.store(seed); window_.store(window);
    epoch_.fetch_add(1);
}

void GeneratorThread::restartStream(double c0, double c1, int nStart, bool standardMode, int seed) {
    startC0_.store(c0); startC1_.store(c1); nStart_.store(nStart);
    standardMode_.store(standardMode ? 1 : 0); seed_.store(seed);
    epoch_.fetch_add(1);
}

void GeneratorThread::publishTarget(std::int64_t seq, double target) {
    if (seq < 0) return;
    targetSlots_[static_cast<std::size_t>(seq) & kSlotMask].store(target, std::memory_order_relaxed);
    publishedSeq_.store(seq, std::memory_order_release);
}

bool GeneratorThread::popNote(GeneratedNote& out) {
    const auto numReady = fifo_.getNumReady();
    if (numReady < 1) return false;
    int s1, n1, s2, n2;
    fifo_.prepareToRead(1, s1, n1, s2, n2);
    if (n1 < 1) { fifo_.finishedRead(0); return false; }
    out = ring_[static_cast<std::size_t>(s1)];
    fifo_.finishedRead(1);
    return true;
}

void GeneratorThread::run() {
    std::uint64_t seenEpoch = 0;
    std::unique_ptr<soc::CandidateScorer> scorer;
    soc::Pcg64 rng = soc::Pcg64::fromNumpySeed(7);
    std::vector<double> startVec, hist;
    std::int64_t nextSeq = 0;

    while (!threadShouldExit()) {
        const auto ep = epoch_.load(std::memory_order_acquire);
        if (ep != seenEpoch || scorer == nullptr) {
            soc::PitchSetSpec spec;
            if (standardMode_.load()) { spec.mode = soc::PitchMode::Standard; spec.edo = 12; }
            else { spec.mode = soc::PitchMode::Free; spec.resolutionCents = resolution_.load(); }
            spec.lowCents = -600.0; spec.highCents = 1800.0;
            scorer = std::make_unique<soc::CandidateScorer>(soc::harmonicTimbre(11, 1.0), soc::candidateCents(spec),
                                                            soc::kGeneratorRefHz);
            rng = soc::Pcg64::fromNumpySeed(static_cast<std::uint64_t>(std::max(0, seed_.load())));
            const int ns = nStart_.load();
            startVec.assign(ns >= 2 ? 2 : 1, startC0_.load());
            if (ns >= 2) startVec[1] = startC1_.load();
            hist.clear();
            nextSeq = 0;
            int s1, n1, s2, n2;
            while (true) {
                const int ready = fifo_.getNumReady();
                if (ready < 1) break;
                fifo_.prepareToRead(1, s1, n1, s2, n2);
                fifo_.finishedRead(n1 > 0 ? n1 : 0);
            }
            lastCandidateCount.store(static_cast<int>(scorer->candidateCount()));
            lastModeStandard.store(standardMode_.load());
            seenEpoch = ep;
        }

        const std::int64_t pub = publishedSeq_.load(std::memory_order_acquire);
        if (nextSeq > pub || fifo_.getFreeSpace() < 1) { sleep(1); continue; }

        // Mirror soc_core.cpp generateStream: window-1 held notes from startVec + hist.
        const int w = window_.load();
        std::vector<double> full(startVec);
        full.insert(full.end(), hist.begin(), hist.end());
        std::vector<double> state;
        if (w > 1) {
            const std::size_t keep = std::min(full.size(), static_cast<std::size_t>(w - 1));
            state.assign(full.end() - static_cast<long>(keep), full.end());
        }
        const auto cands = scorer->candidateCentsView();
        const double target = targetSlots_[static_cast<std::size_t>(nextSeq) & kSlotMask].load(std::memory_order_relaxed);
        const double sigma = sigma_.load(std::memory_order_relaxed);
        const double minSep = minSep_.load();
        const double novelty = novelty_.load();

        std::vector<bool> excluded;
        if (minSep > 0.0 && !state.empty()) {
            excluded.assign(cands.size(), false);
            for (std::size_t i = 0; i < cands.size(); ++i)
                for (double h : state)
                    if (std::fabs(cands[i] - h) < minSep) { excluded[i] = true; break; }
        }
        std::vector<double> logPrior;
        if (novelty > 0.0 && !hist.empty()) {
            const std::size_t memStart = hist.size() > 8 ? hist.size() - 8 : 0;
            logPrior.assign(cands.size(), 0.0);
            for (std::size_t i = 0; i < cands.size(); ++i) {
                int count = 0;
                for (std::size_t j = memStart; j < hist.size(); ++j) {
                    double dd = std::fmod(cands[i] - hist[j] + 600.0, 1200.0);
                    if (dd < 0.0) dd += 1200.0;
                    dd = std::fabs(dd - 600.0);
                    if (dd <= 25.0) ++count;
                }
                logPrior[i] = -novelty * static_cast<double>(count);
            }
        }

        const double t0 = juce::Time::getMillisecondCounterHiRes();
        const auto vals = scorer->score(state);
        std::vector<double> lw(vals.size());
        double maxF = -std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < vals.size(); ++i) {
            const double v = std::isfinite(vals[i]) ? vals[i] : std::numeric_limits<double>::infinity();
            const double z = (v - target) / sigma;
            double lwv = -0.5 * z * z;
            if (!logPrior.empty()) lwv += logPrior[i];
            if (!excluded.empty() && excluded[i]) lwv = -std::numeric_limits<double>::infinity();
            lw[i] = lwv;
            if (std::isfinite(lwv) && lwv > maxF) maxF = lwv;
        }
        if (!std::isfinite(maxF)) { sleep(2); continue; }
        std::vector<double> cdf(vals.size());
        double acc = 0.0;
        for (std::size_t i = 0; i < vals.size(); ++i) { acc += std::exp(lw[i] - maxF); cdf[i] = acc; }
        const double u = rng.nextDouble() * cdf.back();
        std::size_t idx = static_cast<std::size_t>(std::upper_bound(cdf.begin(), cdf.end(), u) - cdf.begin());
        if (idx >= cdf.size()) idx = cdf.size() - 1;
        busyMs.store(busyMs.load() + (juce::Time::getMillisecondCounterHiRes() - t0));
        const double chosen = cands[idx];

        // Realised consonance of the sounding window computed on the generator thread (never audio).
        std::vector<double> soundHz;
        for (double c : state) soundHz.push_back(220.0 * std::pow(2.0, c / 1200.0));
        soundHz.push_back(220.0 * std::pow(2.0, chosen / 1200.0));
        if (soundHz.size() > 1)
            lastRealisedConsonance.store(soc::compositeScore(soundHz, soc::harmonicTimbre(11, 1.0)));

        int s1, n1, s2, n2;
        fifo_.prepareToWrite(1, s1, n1, s2, n2);
        if (n1 >= 1) {
            ring_[static_cast<std::size_t>(s1)] = {chosen, target, nextSeq};
            fifo_.finishedWrite(1);
            hist.push_back(chosen);
            ++nextSeq;
            notesGenerated.fetch_add(1);
        } else {
            fifo_.finishedWrite(0);
            sleep(1);
        }
    }
}

}  // namespace soc

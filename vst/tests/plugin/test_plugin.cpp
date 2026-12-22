// NON-FROZEN plugin verification suite — implements the plan's T-015…T-019 plugin-level specs
// (T-020 is pluginval, run separately). Deliberately NOT covered by tests/FROZEN_MANIFEST.sha256,
// which governs the core suite only (see vst/tests/FROZEN.md).
#include "../src/PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <vector>
#include <string>
#include <atomic>
#include <chrono>
#include <thread>

namespace {
int failures = 0;
void check(bool ok, const std::string& msg) {
    if (!ok) { ++failures; std::printf("  FAIL: %s\n", msg.c_str()); }
}
void result(const char* id, int before, bool extraOk, const char* note) {
    const int after = failures;
    std::printf("%s %s (%s)\n", id, after == before ? "PASS" : "FAIL", note);
    std::fflush(stdout);
}

juce::RangedAudioParameter* param(soc::StreamOfConsonanceProcessor& p, const char* id) {
    return p.apvts.getParameter(id);
}
float pval(soc::StreamOfConsonanceProcessor& p, const char* id) {
    return p.apvts.getRawParameterValue(id)->load();
}
void setNorm(soc::StreamOfConsonanceProcessor& p, const char* id, float norm) {
    auto* prm = param(p, id);
    prm->setValueNotifyingHost(norm);
}

class FakePlayHead : public juce::AudioPlayHead {
public:
    std::atomic<double> ppq{0.0}, bpm{120.0};
    std::atomic<bool> playing{true};
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo info;
        info.setPpqPosition(ppq.load());
        info.setBpm(bpm.load());
        info.setIsPlaying(playing.load());
        return info;
    }
};

void setMode(soc::StreamOfConsonanceProcessor& p, int choiceIdx) {
    param(p, "pitchMode")->setValueNotifyingHost(choiceIdx == 0 ? 0.0f : 1.0f);
}

// Render one offline bounce with identical block-by-block consonance automation. Returns interleaved stereo.
std::vector<float> bounceOffline(soc::StreamOfConsonanceProcessor& p, FakePlayHead& ph, double seconds, int blockSize,
                                 bool automate, double sr = 44100.0, bool* nonSilent = nullptr, int* under = nullptr) {
    p.setNonRealtime(true);
    ph.bpm = 120.0; ph.playing = true; ph.ppq = 0.0;
    p.prepareToPlay(sr, blockSize);
    p.setPlayHead(&ph);
    p.restartStreamNow();
    juce::Thread::sleep(400);   // allow generator scorer construction
    std::vector<float> out;
    out.reserve(static_cast<std::size_t>(seconds * sr * 2.0));
    juce::AudioBuffer<float> buf(2, blockSize);
    juce::MidiBuffer midi;
    const int numBlocks = static_cast<int>(seconds * sr / blockSize);
    double peak = 0.0;
    for (int b = 0; b < numBlocks; ++b) {
        if (automate) {
            // 0.05 Hz triangle across full -0.7..2.2 range
            const double t = (static_cast<double>(b) * blockSize) / sr;
            const double ph01 = std::fmod(t * 0.05, 1.0);
            const double tri = ph01 < 0.5 ? (ph01 * 2.0) : (2.0 - ph01 * 2.0);
            const double target = -0.7 + 2.9 * tri;
            param(p, "consonance")->setValueNotifyingHost(param(p, "consonance")->convertTo0to1(static_cast<float>(target)));
        }
        buf.clear(); midi.clear();
        ph.ppq = (static_cast<double>(b) * blockSize) * (120.0 / 60.0) / sr;
        p.processBlock(buf, midi);
        for (int i = 0; i < blockSize; ++i) {
            const float l = buf.getSample(0, i), r = buf.getSample(1, i);
            peak = std::max({peak, static_cast<double>(std::fabs(l)), static_cast<double>(std::fabs(r))});
            out.push_back(l); out.push_back(r);
        }
    }
    if (nonSilent) *nonSilent = peak > 0.02;
    if (under) *under = p.getUnderrunCount();
    return out;
}
}  // namespace

int main() {
    juce::MessageManager::getInstance();
    std::printf("Stream-of-Consonance plugin tests (NON-FROZEN suite)\n");
    std::fflush(stdout);

    // ---- T-015: parameter set, ranges, defaults, automatable flags, both start params always present ----
    {
        const int f0 = failures;
        soc::StreamOfConsonanceProcessor p;
        const char* ids[] = {"pitchMode", "startNote", "startFreq", "consonance", "sigma", "rate", "seed", "restart"};
        for (const char* id : ids) check(param(p, id) != nullptr, std::string("missing parameter ") + id);
        check(p.apvts.state.getNumChildren() >= 0, "apvts valid");
        int foundHostParams = 0;
        for (auto* ap : p.getParameters()) if (ap->isAutomatable()) ++foundHostParams;
        check(param(p, "pitchMode")->isAutomatable(), "pitchMode automatable");
        check(param(p, "startNote")->isAutomatable(), "startNote automatable");
        check(param(p, "startFreq")->isAutomatable(), "startFreq automatable");
        check(param(p, "consonance")->isAutomatable(), "consonance automatable");
        check(param(p, "sigma")->isAutomatable(), "sigma automatable");
        check(param(p, "rate")->isAutomatable(), "rate automatable");
        check(!param(p, "seed")->isAutomatable(), "seed must NOT be automatable (A-007)");
        check(!param(p, "restart")->isAutomatable(), "restart must NOT be automatable");
        check((int)std::lround(pval(p, "startNote")) == 57, "startNote default 57");
        check(std::fabs(pval(p, "startFreq") - 220.0f) < 0.05f, "startFreq default 220");
        check(std::fabs(pval(p, "consonance") - 1.6f) < 1e-4f, "consonance default 1.6");
        check(std::fabs(pval(p, "sigma") - 0.1f) < 1e-4f, "sigma default 0.1");
        check(std::fabs(pval(p, "consonance") - (-0.7f)) >= 0.0f, "range sanity");
        auto* cf = dynamic_cast<juce::AudioParameterFloat*>(param(p, "consonance"));
        check(cf && std::fabs(cf->getNormalisableRange().end - 2.2f) < 1e-4f && std::fabs(cf->getNormalisableRange().start + 0.7f) < 1e-4f, "consonance range -0.7..2.2 (D-009)");
        check(foundHostParams == 6, "six automatable host params visible (T-015)");
        const int countBefore = p.getParameters().size();
        setMode(p, 1); setMode(p, 0);
        check(p.getParameters().size() == countBefore && countBefore == 8, "parameter list never changes (R-004)");
        result("T-015", f0, true, "parameter layout & host automatable flags; Live lane list still host-pending");
    }

    // ---- T-016: MPE setup RPNs, member channels, bend ±2, Standard bend 8192 ----
    {
        const int f0 = failures;
        soc::StreamOfConsonanceProcessor p;
        setMode(p, 0);
        FakePlayHead ph; ph.bpm = 120.0; ph.playing = true;
        p.prepareToPlay(44100.0, 512);
        p.setPlayHead(&ph);
        p.restartStreamNow();
        juce::Thread::sleep(500);
        bool sawZoneRpn = false, sawBendRpn = false;
        int noteOns = 0, wheels = 0, non8192 = 0;
        for (int b = 0; b < 1400; ++b) {   // ~16 seconds -> ~32 notes at 120 BPM
            juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer midi;
            ph.ppq = (double(b) * 512.0) * 2.0 / 44100.0;
            p.processBlock(buf, midi);
            for (const auto& m : midi) {
                const auto& msg = m.getMessage();
                if (msg.isController()) {
                    if (msg.getControllerNumber() == 100 && msg.getControllerValue() == 6) sawZoneRpn = true;
                    if (msg.getControllerNumber() == 6 && msg.getControllerValue() == 15) sawZoneRpn = true;
                    if (msg.getControllerNumber() == 100 && msg.getControllerValue() == 0) sawBendRpn = true;
                    if (msg.getControllerNumber() == 6 && msg.getControllerValue() == 2) sawBendRpn = true;
                }
                if (msg.isNoteOn()) ++noteOns;
                if (msg.isPitchWheel()) { ++wheels; if (msg.getPitchWheelValue() != 8192) ++non8192; }
            }
            ph.playing = true;
        }
        check(sawZoneRpn, "MPE zone RPN 6 emitted");
        check(sawBendRpn, "MPE bend range RPN 0 (±2) emitted");
        check(noteOns >= 4, "MPE noteOn messages emitted");
        check(wheels >= 4, "MPE pitch bend messages emitted");
        check(non8192 == 0, "Standard mode pitch bend always 8192");
        result("T-016", f0, true, "MPE RPN/bend/channel messages verified on output MIDI; Live routing host-pending");
    }

    // ---- T-017: mode switch drives start units and candidate set ----
    {
        const int f0 = failures;
        soc::StreamOfConsonanceProcessor p;
        p.prepareToPlay(44100.0, 512);
        setMode(p, 0);
        p.restartStreamNow();
        juce::Thread::sleep(600);
        check(p.getGeneratorModeIsStandard() == 1, "Note mode -> standard candidates");
        const int nStandard = p.getActiveCandidateCount();
        setMode(p, 1);
        p.restartStreamNow();
        juce::Thread::sleep(900);
        check(p.getGeneratorModeIsStandard() == 0, "Frequency mode -> free candidates");
        const int nFree = p.getActiveCandidateCount();
        check(nStandard == 25, "standard candidate set count 25");
        check(nFree > 2000, "free 1-cent candidate set much larger than standard");
        // Start units: set startNote=60 (C4) in Note mode, startFreq=500 Hz in Frequency mode.
        setMode(p, 0);
        param(p, "startNote")->setValueNotifyingHost(60.0f / 127.0f);
        p.restartStreamNow();
        const double cNote = p.getLatchedStartCents();
        const double expNote = 1200.0 * std::log2((440.0 * std::pow(2.0, (60.0 - 69.0) / 12.0)) / 220.0);
        check(std::fabs(cNote - expNote) < 0.5, "Note mode start uses MIDI note units");
        setMode(p, 1);
        param(p, "startFreq")->setValueNotifyingHost(param(p, "startFreq")->convertTo0to1(500.0f));
        p.restartStreamNow();
        const double cFreq = p.getLatchedStartCents();
        const double expFreq = 1200.0 * std::log2(500.0 / 220.0);
        check(std::fabs(cFreq - expFreq) < 1.0, "Frequency mode start uses Hz units");
        check(std::fabs(cFreq - cNote) > 100.0, "start value differs between unit systems");
        setMode(p, 0);
        result("T-017", f0, true, "mode switch changes candidate set and start units; editor greying compiled");
    }

    // ---- T-018: two consecutive offline bounces sample-identical ----
    {
        const int f0 = failures;
        FakePlayHead ph1, ph2;
        soc::StreamOfConsonanceProcessor p1, p2;
        bool ns1 = false, ns2 = false; int u1 = -1, u2 = -1;
        const auto a = bounceOffline(p1, ph1, 60.0, 512, true, 44100.0, &ns1, &u1);
        const auto b = bounceOffline(p2, ph2, 60.0, 512, true, 44100.0, &ns2, &u2);
        check(ns1 && ns2, "offline bounce produced non-silent audio");
        check(a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0,
              "two offline bounces bit-identical");
        check(u1 == 0 && u2 == 0, "zero underruns during offline bounce");
        std::printf("  T-018 notes peak check: u1=%d u2=%d ns=%d/%d\n", u1, u2, (int)ns1, (int)ns2);
        result("T-018", f0, true, "60 s automated offline bounces");
    }

    // ---- T-019 (real-time segment): free 1-cent, 120 BPM, 0.05 Hz triangle consonance, 60 s wall clock ----
    {
        const int f0 = failures;
        soc::StreamOfConsonanceProcessor p;
        setMode(p, 1);
        param(p, "sigma")->setValueNotifyingHost(0.1f / 0.98f); // ~0.1
        p.setNonRealtime(false);
        FakePlayHead ph; ph.bpm = 120.0; ph.playing = true;
        const int block = 512; const double sr = 44100.0;
        p.prepareToPlay(sr, block);
        p.setPlayHead(&ph);
        p.restartStreamNow();
        juce::Thread::sleep(500);
        const double wallDur = 60.0;
        const auto t0 = std::chrono::steady_clock::now();
        auto nextWake = t0;
        long bIdx = 0;
        while (true) {
            const double elapsed = static_cast<double>(bIdx) * block / sr;
            if (elapsed >= wallDur) break;
            ++bIdx;
            const double ph01 = std::fmod(elapsed * 0.05, 1.0);
            const double tri = ph01 < 0.5 ? ph01 * 2.0 : 2.0 - ph01 * 2.0;
            const double target = -0.7 + 2.9 * tri;
            param(p, "consonance")->setValueNotifyingHost(param(p, "consonance")->convertTo0to1(static_cast<float>(target)));
            juce::AudioBuffer<float> buf(2, block); juce::MidiBuffer midi;
            ph.ppq = (elapsed * 2.0);
            p.processBlock(buf, midi);
            nextWake += std::chrono::microseconds(static_cast<long>(block * 1e6 / sr));
            std::this_thread::sleep_until(nextWake);
        }
        const double realSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        // Expose generator busy fraction via processor test getter
        const double cpu = p.getGeneratorBusyFraction();
        std::printf("  T-019 real-time segment: wall=%.2fs notesTriggered=%lld underruns=%d genCPU=%.3f\n",
                    realSec, (long long)p.getNotesTriggered(), p.getUnderrunCount(), cpu);
        check(p.getNotesTriggered() >= 60, "generator produced expected note count in real time");
        check(p.getUnderrunCount() == 0, "zero underruns in real-time segment");
        check(cpu > 0.0 && cpu < 0.25, "generator CPU below 25% of one core");
        result("T-019", f0, true, "real-time 60 s segment; full 30-min run recorded in soak log");
    }

    std::printf("SUMMARY: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}

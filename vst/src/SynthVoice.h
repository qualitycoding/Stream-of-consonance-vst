#pragma once
// Pure C++17 additive synth voice (JUCE-free) — S-011, D-003, C-001, R-009.
// Uses the SAME fixed Timbre the scorer uses (11 harmonics, 1/h, partials above 20 kHz muted),
// 20 ms linear attack and 250 ms linear release, window (4) notes sounding at once.
#include "soc_core.h"
#include <cstdint>
#include <string>
#include <vector>

namespace soc {

class SynthVoice {
public:
    explicit SynthVoice(int windowNotes = 4, Timbre timbre = harmonicTimbre(11, 1.0),
                        double maxHz = kMaxHz);   // throws std::logic_error on timbre mismatch

    void prepare(double sampleRate, double noteDurSec);
    void reset();                                    // no allocation; safe on audio thread
    void noteOn(double freqHz, std::int64_t startSampleIndex, float gain = 1.0f);
    void setNoteDuration(double noteDurSec);
    void renderBlock(double* out, int numSamples, std::int64_t blockStartSampleIndex);  // adds into out
    std::size_t activeVoiceCount() const;

    // Offline render matching consonance/render.py's render_stream semantics (peak normalised to 0.8).
    static std::vector<double> renderOffline(const std::vector<double>& notesCents, double sr = 44100.0,
                                             double noteDur = 0.5, int window = 4, double refHz = 220.0);
    static bool writeWav16(const std::string& path, const std::vector<double>& samples, int sr = 44100);

private:
    struct Voice {
        double f0 = 0.0;
        std::int64_t startSample = 0, lengthSamples = 0;
        float gain = 1.0f;
        bool active = false;
    };
    static constexpr int kMaxVoices = 8;
    Timbre timbre_;
    int windowNotes_;
    double maxHz_;
    double sr_ = 44100.0, noteDur_ = 0.5;
    int nextSlot_ = 0;
    std::vector<Voice> voices_;
};

}  // namespace soc

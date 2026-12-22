#include "SynthVoice.h"
#include <cmath>
#include <stdexcept>
#include <cstdio>

namespace soc {

SynthVoice::SynthVoice(int windowNotes, Timbre timbre, double maxHz)
    : timbre_(std::move(timbre)), windowNotes_(windowNotes), maxHz_(maxHz) {
    // C++ equivalent of CompositeModel.check_timbre (D-003): synth and scorer must share a timbre.
    if (!(timbre_ == harmonicTimbre(11, 1.0)))
        throw std::logic_error("SynthVoice: timbre differs from the model's fixed scorer timbre (D-003)");
    if (windowNotes_ < 1) throw std::invalid_argument("SynthVoice: windowNotes must be >= 1");
    voices_.resize(kMaxVoices);   // allocated in constructor, never in renderBlock
}

void SynthVoice::prepare(double sampleRate, double noteDurSec) {
    sr_ = sampleRate > 0.0 ? sampleRate : 44100.0;
    noteDur_ = noteDurSec > 0.0 ? noteDurSec : 0.5;
    reset();
}

void SynthVoice::reset() {
    for (auto& v : voices_) v.active = false;
    nextSlot_ = 0;
}

void SynthVoice::noteOn(double freqHz, std::int64_t startSampleIndex, float gain) {
    if (!(freqHz > 0.0) || !std::isfinite(freqHz)) return;
    // Deterministic slot assignment: first inactive slot in fixed scan order, else oldest slot.
    int chosen = -1;
    for (int i = 0; i < kMaxVoices; ++i)
        if (!voices_[i].active) { chosen = i; break; }
    if (chosen < 0) {
        chosen = 0;
        std::int64_t oldestEnd = INT64_MAX;
        for (int i = 0; i < kMaxVoices; ++i) {
            const auto endAt = voices_[i].startSample + voices_[i].lengthSamples;
            if (endAt < oldestEnd) { oldestEnd = endAt; chosen = i; }
        }
    }
    auto& v = voices_[static_cast<std::size_t>(chosen)];
    v.f0 = freqHz;
    v.startSample = startSampleIndex;
    v.lengthSamples = static_cast<std::int64_t>(noteDur_ * static_cast<double>(windowNotes_) * sr_);
    if (v.lengthSamples < 1) v.lengthSamples = 1;
    v.gain = gain;
    v.active = true;
}

void SynthVoice::setNoteDuration(double noteDurSec) {
    if (noteDurSec > 0.0) noteDur_ = noteDurSec;
}

void SynthVoice::renderBlock(double* out, int numSamples, std::int64_t blockStartSampleIndex) {
    const int att = static_cast<int>(0.02 * sr_);
    const int rel = static_cast<int>(0.25 * sr_);
    constexpr double twoPi = 6.283185307179586476925286766559;
    for (int i = 0; i < numSamples; ++i) {
        const std::int64_t g = blockStartSampleIndex + i;
        double sum = 0.0;
        for (auto& v : voices_) {
            if (!v.active) continue;
            const std::int64_t s = g - v.startSample;
            if (s < 0) continue;
            if (s >= v.lengthSamples) { v.active = false; continue; }
            double env = 1.0;
            if (s < att) env = static_cast<double>(s) / static_cast<double>(att - 1 > 0 ? att - 1 : 1);
            else if (s >= v.lengthSamples - rel) {
                const std::int64_t k = s - (v.lengthSamples - rel);
                env = 1.0 - static_cast<double>(k) / static_cast<double>(rel - 1 > 0 ? rel - 1 : 1);
            }
            double tone = 0.0;
            const double t = static_cast<double>(s) / sr_;
            for (std::size_t p = 0; p < timbre_.ratios.size(); ++p) {
                const double f = v.f0 * timbre_.ratios[p];
                if (f < maxHz_) tone += timbre_.amps[p] * std::sin(twoPi * f * t);
            }
            sum += tone * env * v.gain;
        }
        out[i] += sum;
    }
}

std::size_t SynthVoice::activeVoiceCount() const {
    std::size_t n = 0;
    for (const auto& v : voices_) if (v.active) ++n;
    return n;
}

std::vector<double> SynthVoice::renderOffline(const std::vector<double>& notesCents, double sr,
                                              double noteDur, int window, double refHz) {
    // Mirrors render.py: dur = noteDur * (len + sustain) + 0.3, s = int(k * noteDur * sr), peak to 0.8.
    const double dur = noteDur * (static_cast<double>(notesCents.size()) + window) + 0.3;
    std::vector<double> y(static_cast<std::size_t>(dur * sr), 0.0);
    SynthVoice synth(window);
    synth.prepare(sr, noteDur);
    std::vector<std::int64_t> starts(notesCents.size());
    for (std::size_t k = 0; k < notesCents.size(); ++k)
        starts[k] = static_cast<std::int64_t>(k * noteDur * sr);
    std::size_t nextNote = 0;
    const int chunk = 256;
    for (std::size_t pos = 0; pos < y.size(); pos += static_cast<std::size_t>(chunk)) {
        const int n = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(chunk), y.size() - pos));
        while (nextNote < notesCents.size() && starts[nextNote] < static_cast<std::int64_t>(pos) + n) {
            const double f0 = refHz * std::pow(2.0, notesCents[nextNote] / 1200.0);
            synth.noteOn(f0, starts[nextNote]);
            ++nextNote;
        }
        synth.renderBlock(y.data() + pos, n, static_cast<std::int64_t>(pos));
    }
    double peak = 0.0;
    for (double x : y) peak = std::max(peak, std::fabs(x));
    const double scale = peak > 1e-12 ? (0.8 / peak) : 1.0;
    for (double& x : y) x *= scale;
    return y;
}

bool SynthVoice::writeWav16(const std::string& path, const std::vector<double>& samples, int sr) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const std::uint32_t dataBytes = static_cast<std::uint32_t>(samples.size() * 2);
    auto u32 = [&](std::uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](std::uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + dataBytes); std::fwrite("WAVE", 1, 4, f);
    std::fwrite("fmt ", 1, 4, f); u32(16); u16(1); u16(1); u32(static_cast<std::uint32_t>(sr));
    u32(static_cast<std::uint32_t>(sr * 2)); u16(2); u16(16);
    std::fwrite("data", 1, 4, f); u32(dataBytes);
    for (double x : samples) {
        int v = static_cast<int>(x * 32767.0);
        if (v > 32767) v = 32767; if (v < -32768) v = -32768;
        u16(static_cast<std::uint16_t>(static_cast<short>(v)));
    }
    std::fclose(f);
    return true;
}

}  // namespace soc

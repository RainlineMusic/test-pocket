#pragma once
#include <algorithm>
#include <cmath>

namespace pocket {
class SidechainNormalizer {
    static constexpr float minimumReference = .015848932f; // Maximum boost: 36 dB.
    static constexpr float learningFloor = .001f; // Do not learn noise below -60 dBFS.
    float reference = 0.f, hitPeak = 0.f, gain = 1.f, blend = 0.f, step = 1.f;
    int measurementSamples = 1, remaining = 0;
    bool enabled = false;
public:
    void reset(double sampleRate) noexcept {
        reference = hitPeak = blend = 0.f; gain = 1.f; remaining = 0; enabled = false;
        measurementSamples = std::max(1, int(std::ceil(sampleRate * .025)));
        step = float(1. / std::max(1., sampleRate * .005));
    }
    void setEnabled(bool value) noexcept {
        if (value && !enabled) { reference = hitPeak = 0.f; remaining = 0; }
        enabled = value;
    }
    bool running() const noexcept { return enabled || blend > 0.f; }
    void observe(float peak, bool newHit) noexcept {
        if (!running()) return;
        peak = std::isfinite(peak) ? std::max(0.f, peak) : 0.f;
        if (newHit) { hitPeak = 0.f; remaining = measurementSamples; }
        if (remaining > 0) {
            hitPeak = std::max(hitPeak, peak);
            if (--remaining == 0 && hitPeak >= learningFloor) reference = hitPeak;
        }
        // Louder peaks are safe immediately. A lower reference is accepted only
        // after measuring a fresh hit, never by following its decaying tail.
        if (reference > 0.f) reference = std::max(reference, peak);
    }
    float process(float control) noexcept {
        if (!running()) return control;
        const float target = reference > 0.f ? 1.f / std::max(reference, minimumReference) : 1.f;
        gain += step * (target - gain);
        blend = enabled ? std::min(1.f, blend + step) : std::max(0.f, blend - step);
        return scale(control);
    }
    float scale(float control) const noexcept {
        if (blend == 0.f) return control;
        const float magnitude = std::abs(control * gain);
        const float noiseGate = std::clamp((magnitude - .0001f) / .00015f, 0.f, 1.f);
        const float normalised = std::clamp(control * gain * noiseGate, 0.f, 1.f);
        return blend == 1.f ? normalised : control + blend * (normalised - control);
    }
};
}

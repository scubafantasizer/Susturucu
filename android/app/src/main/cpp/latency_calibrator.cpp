// latency_calibrator.cpp
#include "latency_calibrator.h"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <android/log.h>

#define TAG "Susturucu/Calibrator"

static constexpr float PI = 3.14159265358979323846f;

LatencyCalibrator::LatencyCalibrator(int sample_rate, int max_delay_ms,
                                     float pulse_amplitude)
    : sample_rate_(sample_rate),
      max_delay_samples_((int)(sample_rate * max_delay_ms / 1000.0f)),
      pulse_amplitude_(pulse_amplitude),
      play_pos_(0),
      record_pos_(0),
      state_(CalibrationState::Idle),
      delay_samples_(0)
{
    buildPulse();
    recording_.resize(max_delay_samples_ + (int)pulse_.size(), 0.0f);
}

// Build a Ricker (Mexican-hat / Gaussian-modulated sinc) wavelet at 1 kHz.
// Duration: 4 cycles at 1 kHz = 4 ms.
void LatencyCalibrator::buildPulse() {
    const float f0      = 1000.0f; // Hz
    const int   n_cyc   = 4;
    const int   n_samps = (int)(n_cyc * sample_rate_ / f0);

    pulse_.resize(n_samps);
    for (int i = 0; i < n_samps; ++i) {
        float t     = (float)i / (float)sample_rate_;
        float sigma = (float)n_cyc / (2.0f * f0);
        float env   = std::exp(-0.5f * (t - sigma) * (t - sigma) / (sigma * sigma * 0.25f));
        pulse_[i]   = pulse_amplitude_ * env * std::sin(2.0f * PI * f0 * t);
    }
}

bool LatencyCalibrator::start() {
    if (state_ == CalibrationState::Playing ||
        state_ == CalibrationState::Correlating) {
        return false;
    }
    std::fill(recording_.begin(), recording_.end(), 0.0f);
    play_pos_   = 0;
    record_pos_ = 0;
    state_      = CalibrationState::Playing;
    __android_log_print(ANDROID_LOG_INFO, TAG, "Calibration started, pulse length=%d", (int)pulse_.size());
    return true;
}

float LatencyCalibrator::getOutputSample() {
    if (state_ != CalibrationState::Playing) return 0.0f;

    float out = 0.0f;
    if (play_pos_ < (int)pulse_.size()) {
        out = pulse_[play_pos_++];
    } else {
        // Pulse finished — now we just capture mic for the remaining window
        // We stay in Playing state until the recording buffer is full
    }
    return out;
}

void LatencyCalibrator::feedInputSample(float sample) {
    if (state_ != CalibrationState::Playing) return;

    if (record_pos_ < (int)recording_.size()) {
        recording_[record_pos_++] = sample;
    }

    if (record_pos_ >= (int)recording_.size()) {
        state_ = CalibrationState::Correlating;
        runCrossCorrelation();
    }
}

// Normalized cross-correlation between pulse_ and recording_.
// We search only lags 0 .. max_delay_samples_ to avoid wrapping.
void LatencyCalibrator::runCrossCorrelation() {
    const int P = (int)pulse_.size();
    const int R = (int)recording_.size();
    const int max_lag = R - P;

    float best_corr = -1e30f;
    int   best_lag  = 0;

    // Precompute pulse energy
    float pulse_energy = 0.0f;
    for (float s : pulse_) pulse_energy += s * s;
    if (pulse_energy < 1e-12f) {
        __android_log_print(ANDROID_LOG_ERROR, TAG, "Pulse energy too low — mic gain issue?");
        state_ = CalibrationState::Failed;
        return;
    }

    for (int lag = 0; lag <= max_lag; ++lag) {
        float corr = 0.0f;
        float rec_energy = 0.0f;
        for (int i = 0; i < P; ++i) {
            corr       += pulse_[i] * recording_[lag + i];
            rec_energy += recording_[lag + i] * recording_[lag + i];
        }
        // Normalized: divide by sqrt(pulse_e * rec_e)
        float denom = std::sqrt(pulse_energy * rec_energy + 1e-12f);
        float normed = corr / denom;

        if (normed > best_corr) {
            best_corr = normed;
            best_lag  = lag;
        }
    }

    delay_samples_ = best_lag;
    state_         = CalibrationState::Done;

    __android_log_print(ANDROID_LOG_INFO, TAG,
        "Calibration done: D=%d samples (%.1f ms), peak_corr=%.4f",
        delay_samples_,
        (float)delay_samples_ / (float)sample_rate_ * 1000.0f,
        best_corr);

    if (best_corr < 0.3f) {
        __android_log_print(ANDROID_LOG_WARN, TAG,
            "Low peak correlation (%.2f) — result may be unreliable. "
            "Try calibrating in a quieter environment.", best_corr);
    }
}

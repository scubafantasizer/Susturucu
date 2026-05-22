// crest_factor_guard.cpp
#include "crest_factor_guard.h"
#include <algorithm>

CrestFactorGuard::CrestFactorGuard(int window_samples, float threshold, int hold_samples)
    : window_(window_samples),
      threshold_(threshold),
      hold_samples_(hold_samples),
      sum_sq_(0.0f),
      peak_(0.0f),
      hold_counter_(0),
      gated_(false)
{}

float CrestFactorGuard::gate(float input_sample, float anti_noise_sample) {
    float abs_in = std::abs(input_sample);

    // ── Update rolling window ──────────────────────────────────────────────
    buf_.push_back(input_sample);
    sum_sq_ += input_sample * input_sample;

    if ((int)buf_.size() > window_) {
        float old = buf_.front();
        buf_.pop_front();
        sum_sq_ -= old * old;
        if (sum_sq_ < 0.0f) sum_sq_ = 0.0f; // guard float drift
    }

    // ── Update peak (decays toward current abs_in each sample) ────────────
    // Simple peak tracker: peak decays by 0.1% per sample when no new max.
    if (abs_in > peak_) {
        peak_ = abs_in;
    } else {
        peak_ *= 0.999f;
    }

    // ── Compute crest factor ───────────────────────────────────────────────
    float rms = std::sqrt(sum_sq_ / (float)buf_.size() + 1e-12f);
    float cf  = peak_ / (rms + 1e-12f);

    // ── Gate logic ─────────────────────────────────────────────────────────
    if (cf > threshold_) {
        // Transient detected — engage gate, reset hold counter
        gated_        = true;
        hold_counter_ = hold_samples_;
    } else if (gated_) {
        // CF back below threshold — count down hold period
        if (hold_counter_ > 0) {
            --hold_counter_;
        } else {
            gated_ = false;
        }
    }

    return gated_ ? 0.0f : anti_noise_sample;
}

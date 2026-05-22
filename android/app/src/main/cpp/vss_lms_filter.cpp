// vss_lms_filter.cpp
// ---------------------------------------------------------------------------
// Variable Step-Size LMS adaptive filter — see header for theory.
// All math runs in single-precision float for ARM NEON friendliness.
// ---------------------------------------------------------------------------

#include "vss_lms_filter.h"
#include <cstring>
#include <cmath>
#include <algorithm>

VSSLMSFilter::VSSLMSFilter(int filter_length, int sample_rate,
                            float alpha, float gamma)
    : N_(filter_length),
      alpha_(alpha),
      gamma_(gamma),
      mu_(1e-4f),          // initial step size
      mu_min_(1e-8f),
      mu_max_(0.5f),
      w_(filter_length, 0.0f),
      x_(filter_length, 0.0f),
      xi_(0)
{
    (void)sample_rate; // reserved for future band-limit logic
}

float VSSLMSFilter::process(float reference) {
    // ── Write new reference sample into circular buffer ───────────────────
    x_[xi_] = reference;

    // ── Compute filter output y = w^T * x ─────────────────────────────────
    // Walk the circular buffer from newest to oldest.
    float y = 0.0f;
    int idx = xi_;
    for (int i = 0; i < N_; ++i) {
        y += w_[i] * x_[idx];
        idx = (idx == 0) ? (N_ - 1) : (idx - 1);
    }

    // ── Error: the filter is trying to predict the noise.
    //    e[n] = reference[n] - y[n]
    //    (We want y to match reference so that -y cancels it.)
    float e = reference - y;

    // ── Update variable step size ──────────────────────────────────────────
    //   μ[n] = α * μ[n-1] + γ * e²[n]
    mu_ = alpha_ * mu_ + gamma_ * (e * e);
    mu_ = std::clamp(mu_, mu_min_, mu_max_);

    // ── Update coefficients: w[n+1] = w[n] + 2μ * e * x[n] ───────────────
    float two_mu_e = 2.0f * mu_ * e;
    idx = xi_;
    for (int i = 0; i < N_; ++i) {
        w_[i] += two_mu_e * x_[idx];
        idx = (idx == 0) ? (N_ - 1) : (idx - 1);
    }

    // ── Advance circular buffer index ──────────────────────────────────────
    xi_ = (xi_ + 1) % N_;

    // ── Anti-noise: invert the filter output ──────────────────────────────
    // The filter output y approximates the noise waveform.
    // Playing -y through the headphone creates destructive interference.
    return -y;
}

void VSSLMSFilter::reset() {
    std::fill(w_.begin(), w_.end(), 0.0f);
    std::fill(x_.begin(), x_.end(), 0.0f);
    xi_ = 0;
    mu_ = 1e-4f;
}

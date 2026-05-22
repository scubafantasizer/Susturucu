#pragma once
// vss_lms_filter.h  — Variable Step-Size LMS adaptive filter
// ---------------------------------------------------------------------------
// Implements a VSS-LMS (Variable Step-Size Least Mean Squares) adaptive
// filter for real-time periodic noise cancellation.
//
// Theory:
//   The classic LMS update rule is:
//       w[n+1] = w[n] + 2 * μ * e[n] * x[n]
//   where x[n] is the reference input vector, e[n] = d[n] - y[n] is the
//   error between the desired signal and the filter output, and μ is the
//   step size.
//
//   In VSS-LMS, μ is not fixed. It adapts each sample:
//       μ[n] = α * μ[n-1] + γ * e²[n]
//   where α (momentum) keeps the step from jumping erratically and
//   γ (sensitivity) scales how strongly the error updates the step.
//   This gives fast initial convergence and low steady-state misadjustment.
//
// Usage:
//   1. Construct with filter_length and sample_rate.
//   2. For each audio frame, call process(reference_sample) → anti_noise.
//   3. Call reset() if the noise character changes radically.
// ---------------------------------------------------------------------------

#include <cstdint>
#include <vector>

class VSSLMSFilter {
public:
    // filter_length : number of taps (longer = catches lower frequencies,
    //                 costs more CPU). 256–512 is practical for phone hardware.
    // sample_rate   : Hz, used only for documentation / future band-limiting.
    // alpha         : momentum coefficient for step-size update (0 < α < 1).
    //                 0.99 is a safe starting point.
    // gamma         : sensitivity of step-size to error energy (tiny, ~1e-6).
    VSSLMSFilter(int filter_length, int sample_rate,
                 float alpha = 0.99f, float gamma = 1e-6f);

    // Process one sample.
    // reference : microphone sample (already delayed by hardware offset D).
    // Returns   : anti-noise sample to mix into output (right channel).
    float process(float reference);

    // Zero all coefficients and step state. Call after a calibration change.
    void reset();

    // Read current estimated step size (diagnostic use).
    float currentStepSize() const { return mu_; }

private:
    int    N_;          // filter length (taps)
    float  alpha_;      // step-size momentum
    float  gamma_;      // step-size sensitivity to error²
    float  mu_;         // current variable step size
    float  mu_min_;     // clamp: never let step size go below this
    float  mu_max_;     // clamp: never let step size go above this

    std::vector<float> w_;  // filter coefficients w[0..N-1]
    std::vector<float> x_;  // circular reference buffer x[0..N-1]
    int                xi_; // circular buffer write index
};

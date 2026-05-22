#pragma once
// crest_factor_guard.h — Transient detection gate
// ---------------------------------------------------------------------------
// The crest factor of a signal is:
//     CF = peak / RMS
//
// Stationary noise (hum, drone, HVAC) has a low crest factor — typically
// CF < 3.0.  A transient (cough, impact, horn) has CF >> 4.0 for the
// duration of the event.
//
// When a transient is detected, the guard returns GATED (output = 0),
// preventing the adaptive filter from injecting a delayed anti-noise pulse
// that would sound worse than the original transient.
//
// The guard releases back to PASS after the signal returns to stationary
// for a hold window of hold_samples.
// ---------------------------------------------------------------------------

#include <cstdint>
#include <cmath>
#include <deque>

class CrestFactorGuard {
public:
    // window_samples : rolling RMS window length (e.g. 256 at 48 kHz ≈ 5 ms)
    // threshold      : CF ratio above which a transient is declared (default 4.0)
    // hold_samples   : how many samples to hold the gate after CF drops below
    //                  threshold again (default 960 = 20 ms at 48 kHz)
    CrestFactorGuard(int window_samples = 256,
                     float threshold = 4.0f,
                     int hold_samples = 960);

    // Feed one input sample. Returns:
    //   anti_noise_sample if the gate is OPEN (stationary noise detected)
    //   0.0f              if the gate is CLOSED (transient detected)
    float gate(float input_sample, float anti_noise_sample);

    bool isGated() const { return gated_; }

private:
    int   window_;
    float threshold_;
    int   hold_samples_;

    std::deque<float> buf_;  // rolling window of input samples
    float             sum_sq_; // running sum of squares for RMS
    float             peak_;   // running peak magnitude in window

    int  hold_counter_; // counts down after transient clears
    bool gated_;
};

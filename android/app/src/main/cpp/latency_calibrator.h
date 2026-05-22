#pragma once
// latency_calibrator.h — Hardware round-trip latency measurement
// ---------------------------------------------------------------------------
// On first run, Susturucu needs to know the audio round-trip delay D
// for the current device — i.e. how many samples elapse between a sample
// being written to the output buffer and the same sample arriving at the
// microphone input buffer.
//
// Method: cross-correlation
//   1. Play a brief, spectrally-flat, inaudible (below hearing threshold)
//      calibration pulse on the output.
//   2. Record the microphone input for a window of max_delay_samples.
//   3. Cross-correlate the transmitted pulse with the received recording.
//   4. The lag at peak correlation is D.
//
// The pulse is a Gaussian-modulated sinc (Ricker wavelet) at 1 kHz,
// scaled to a peak amplitude that is below the audible threshold for
// most adults (~-60 dBFS) but detectable by the ADC.
//
// After calibration, D is stored and retrieved via getDelaySamples().
// ---------------------------------------------------------------------------

#include <cstdint>
#include <vector>
#include <functional>

enum class CalibrationState {
    Idle,
    Playing,    // pulse sent, waiting for echo
    Correlating,
    Done,
    Failed
};

class LatencyCalibrator {
public:
    // sample_rate      : Hz (e.g. 48000)
    // max_delay_ms     : maximum expected hardware latency in ms (default 200)
    // pulse_amplitude  : 0.0–1.0 full scale. Keep < 0.01 (−40 dBFS) to stay
    //                    below comfortable audibility. Default: 0.003 (−50 dBFS)
    LatencyCalibrator(int sample_rate,
                      int max_delay_ms = 200,
                      float pulse_amplitude = 0.003f);

    // Begin calibration. Returns false if already running.
    bool start();

    // Call from the audio thread's output callback.
    // Returns the next output sample (pulse during play phase, else 0).
    float getOutputSample();

    // Call from the audio thread's input callback with each mic sample.
    void feedInputSample(float sample);

    // Current state.
    CalibrationState state() const { return state_; }

    // Valid only when state == Done.
    int getDelaySamples() const { return delay_samples_; }
    float getDelayMs() const {
        return (float)delay_samples_ / (float)sample_rate_ * 1000.0f;
    }

private:
    int   sample_rate_;
    int   max_delay_samples_;
    float pulse_amplitude_;

    std::vector<float> pulse_;         // transmitted pulse waveform
    std::vector<float> recording_;     // captured mic window

    int play_pos_;      // current position in pulse playback
    int record_pos_;    // current position in recording capture

    CalibrationState state_;
    int              delay_samples_;

    void buildPulse();
    void runCrossCorrelation();
};

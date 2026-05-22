#pragma once
// oboe_engine.h — Oboe audio stream manager
// ---------------------------------------------------------------------------
// Opens two Oboe streams:
//   1. INPUT stream  — microphone, LowLatency, Exclusive, mono
//   2. OUTPUT stream — speaker/headphone, LowLatency, Exclusive, stereo
//
// The processing chain for each output frame:
//   a. Read one mic sample from the lock-free ring buffer.
//   b. Look up the delayed reference (offset by D samples).
//   c. Run VSSLMSFilter on the delayed reference → anti_noise.
//   d. Run CrestFactorGuard on (mic_sample, anti_noise) → gated_noise.
//   e. Output: Left  = 0.0 (clean, user's audio from phone is mixed here)
//              Right = gated_noise
//
// Note: phone media audio is NOT routed through this engine.
// The user plays their own music/podcast normally; the right-channel
// anti-noise is mixed at the hardware level via the shared audio session.
// ---------------------------------------------------------------------------

#include <oboe/Oboe.h>
#include <memory>
#include <atomic>
#include <array>
#include "vss_lms_filter.h"
#include "crest_factor_guard.h"
#include "latency_calibrator.h"

class OboeEngine : public oboe::AudioStreamDataCallback,
                   public oboe::AudioStreamErrorCallback {
public:
    OboeEngine();
    ~OboeEngine();

    // Open streams and start processing.
    bool start();

    // Stop and close streams.
    void stop();

    // Trigger a latency calibration run. Non-blocking.
    bool startCalibration();

    // Query calibration state.
    CalibrationState calibrationState() const;
    int              calibrationDelaySamples() const;

    // Toggle noise cancellation on/off.
    void setEnabled(bool enabled) { enabled_.store(enabled); }
    bool isEnabled() const        { return enabled_.load(); }

    // Oboe callbacks
    oboe::DataCallbackResult onAudioReady(
        oboe::AudioStream* stream,
        void* audio_data,
        int32_t num_frames) override;

    void onErrorAfterClose(
        oboe::AudioStream* stream,
        oboe::Result error) override;

private:
    static constexpr int kSampleRate    = 48000;
    static constexpr int kFilterLength  = 384;   // ~8 ms at 48 kHz
    static constexpr int kRingSize      = 8192;  // mic ring buffer

    std::shared_ptr<oboe::AudioStream> input_stream_;
    std::shared_ptr<oboe::AudioStream> output_stream_;

    std::unique_ptr<VSSLMSFilter>     filter_;
    std::unique_ptr<CrestFactorGuard> guard_;
    std::unique_ptr<LatencyCalibrator> calibrator_;

    // Lock-free ring buffer for mic samples (written by input callback,
    // read by output callback).
    std::array<float, kRingSize> ring_;
    std::atomic<int> write_idx_{0};
    std::atomic<int> read_idx_{0};

    // Delay line for the reference signal (length = D samples, max 200 ms).
    std::vector<float> delay_line_;
    int                delay_write_idx_{0};
    int                delay_samples_{0};   // set after calibration

    std::atomic<bool> enabled_{false};
    std::atomic<bool> in_calibration_{false};

    bool openInputStream();
    bool openOutputStream();
    void processFrame(float mic_sample, float& out_left, float& out_right);
};

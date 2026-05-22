// oboe_engine.cpp
#include "oboe_engine.h"
#include <android/log.h>
#include <cstring>

#define TAG "Susturucu/OboeEngine"

OboeEngine::OboeEngine()
    : filter_(std::make_unique<VSSLMSFilter>(kFilterLength, kSampleRate)),
      guard_(std::make_unique<CrestFactorGuard>(256, 4.0f, 960)),
      calibrator_(std::make_unique<LatencyCalibrator>(kSampleRate, 200, 0.003f))
{
    ring_.fill(0.0f);
    // Allocate max delay line: 200 ms at 48 kHz = 9600 samples
    delay_line_.assign(9600, 0.0f);
}

OboeEngine::~OboeEngine() {
    stop();
}

bool OboeEngine::start() {
    if (!openInputStream())  return false;
    if (!openOutputStream()) return false;
    return true;
}

void OboeEngine::stop() {
    if (input_stream_)  { input_stream_->stop();  input_stream_->close();  }
    if (output_stream_) { output_stream_->stop(); output_stream_->close(); }
    input_stream_.reset();
    output_stream_.reset();
}

bool OboeEngine::openInputStream() {
    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Input)
           .setPerformanceMode(oboe::PerformanceMode::LowLatency)
           .setSharingMode(oboe::SharingMode::Exclusive)
           .setFormat(oboe::AudioFormat::Float)
           .setChannelCount(oboe::ChannelCount::Mono)
           .setSampleRate(kSampleRate)
           .setDataCallback(this)
           .setErrorCallback(this);

    oboe::Result result = builder.openStream(input_stream_);
    if (result != oboe::Result::OK) {
        __android_log_print(ANDROID_LOG_ERROR, TAG,
            "Failed to open input stream: %s", oboe::convertToText(result));
        return false;
    }
    input_stream_->requestStart();
    __android_log_print(ANDROID_LOG_INFO, TAG, "Input stream opened. "
        "Burst=%d frames, SampleRate=%d",
        input_stream_->getFramesPerBurst(),
        input_stream_->getSampleRate());
    return true;
}

bool OboeEngine::openOutputStream() {
    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Output)
           .setPerformanceMode(oboe::PerformanceMode::LowLatency)
           .setSharingMode(oboe::SharingMode::Exclusive)
           .setFormat(oboe::AudioFormat::Float)
           .setChannelCount(oboe::ChannelCount::Stereo)
           .setSampleRate(kSampleRate)
           .setDataCallback(this)
           .setErrorCallback(this);

    oboe::Result result = builder.openStream(output_stream_);
    if (result != oboe::Result::OK) {
        __android_log_print(ANDROID_LOG_ERROR, TAG,
            "Failed to open output stream: %s", oboe::convertToText(result));
        return false;
    }
    output_stream_->requestStart();
    return true;
}

bool OboeEngine::startCalibration() {
    if (!calibrator_->start()) return false;
    in_calibration_.store(true);
    return true;
}

CalibrationState OboeEngine::calibrationState() const {
    return calibrator_->state();
}

int OboeEngine::calibrationDelaySamples() const {
    return calibrator_->getDelaySamples();
}

// ── Output callback (hot path — no allocations, no locks) ─────────────────
oboe::DataCallbackResult OboeEngine::onAudioReady(
    oboe::AudioStream* stream,
    void* audio_data,
    int32_t num_frames)
{
    auto* out = static_cast<float*>(audio_data);

    if (stream == output_stream_.get()) {
        for (int i = 0; i < num_frames; ++i) {
            // Drain one mic sample from ring buffer
            float mic = 0.0f;
            int r = read_idx_.load(std::memory_order_relaxed);
            int w = write_idx_.load(std::memory_order_acquire);
            if (r != w) {
                mic = ring_[r];
                read_idx_.store((r + 1) % kRingSize, std::memory_order_release);
            }

            float left = 0.0f, right = 0.0f;
            processFrame(mic, left, right);

            out[i * 2]     = left;
            out[i * 2 + 1] = right;
        }
        return oboe::DataCallbackResult::Continue;
    }

    if (stream == input_stream_.get()) {
        auto* in = static_cast<float*>(audio_data);
        for (int i = 0; i < num_frames; ++i) {
            float sample = in[i];

            // Feed calibrator while active
            if (in_calibration_.load(std::memory_order_relaxed)) {
                calibrator_->feedInputSample(sample);
                if (calibrator_->state() == CalibrationState::Done) {
                    delay_samples_ = calibrator_->getDelaySamples();
                    in_calibration_.store(false);
                    filter_->reset();
                } else if (calibrator_->state() == CalibrationState::Failed) {
                    in_calibration_.store(false);
                }
            }

            // Write mic sample into ring buffer
            int w = write_idx_.load(std::memory_order_relaxed);
            ring_[w] = sample;
            write_idx_.store((w + 1) % kRingSize, std::memory_order_release);
        }
        return oboe::DataCallbackResult::Continue;
    }

    return oboe::DataCallbackResult::Continue;
}

void OboeEngine::processFrame(float mic, float& out_left, float& out_right) {
    out_left = 0.0f;

    if (!enabled_.load(std::memory_order_relaxed)) {
        out_right = 0.0f;
        return;
    }

    // ── Write mic into delay line ──────────────────────────────────────────
    delay_line_[delay_write_idx_] = mic;
    delay_write_idx_ = (delay_write_idx_ + 1) % (int)delay_line_.size();

    // ── Read delayed reference ─────────────────────────────────────────────
    int ref_idx = ((int)delay_line_.size() + delay_write_idx_ - delay_samples_)
                  % (int)delay_line_.size();
    float reference = delay_line_[ref_idx];

    // ── VSS-LMS filter ────────────────────────────────────────────────────
    float anti_noise = filter_->process(reference);

    // ── Crest factor guard ────────────────────────────────────────────────
    out_right = guard_->gate(mic, anti_noise);
}

void OboeEngine::onErrorAfterClose(oboe::AudioStream* stream, oboe::Result error) {
    __android_log_print(ANDROID_LOG_ERROR, TAG,
        "Stream error: %s — attempting restart", oboe::convertToText(error));
    stop();
    start();
}

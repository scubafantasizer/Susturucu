# Susturucu — Adaptive Noise Cancellation for the Rest of Us

> A software noise suppressor for people who cannot afford active noise-cancelling headphones —
> built on pure signal processing, zero AI, and a single honest promise:
> *if the noise repeats, we will cancel it.*

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0)
[![Platform: Android](https://img.shields.io/badge/platform-Android%205.0%2B-green.svg)](https://developer.android.com)
[![Architecture: Native C++](https://img.shields.io/badge/audio%20engine-C%2B%2B%20%2F%20Oboe-red.svg)](https://github.com/google/oboe)
[![Status: Experimental](https://img.shields.io/badge/status-experimental-orange.svg)](https://github.com/)

---

> **⚠️ Experimental Software**
> Susturucu is in an early experimental phase. Active-noise cancellation in software
> is fundamentally harder than in hardware — the physics are unforgiving and the margin
> for error is measured in microseconds. Use it knowing that. Fork it, break it, improve it.

---

## Why "Susturucu"?

*Susturucu* is the Turkish word for **silencer** — the suppressor fitted to a firearm
to reduce its report. But the word carries a quieter meaning in everyday speech too.
*Susturmak* means simply *to silence*, *to hush*, *to make still*.

A mother hushing a room before a child falls asleep. A librarian raising one finger.
The moment a window is closed and the street disappears.

That is what this project reaches for. Not total silence — that is a hardware problem —
but the specific, targeted silencing of the noise that does not need to be there:
the tram that passes every four minutes, the ventilation hum that never stops,
the low-frequency rumble of a city that has simply forgotten you are trying to think.

These sounds are periodic. They repeat. And anything that repeats can, in principle, be subtracted.

---

## Why This Exists

Active noise-cancelling headphones are good. They are also, depending on where you live,
the price of several weeks of groceries.

The gap between "can afford ANC" and "cannot afford ANC" is not a gap in need —
it is a gap in access. Students in loud dormitories. Commuters on buses they share
with dozens of strangers. People who work from home next to a street they did not choose.
People who simply want to read in peace.

Susturucu does not pretend to match dedicated ANC hardware. It cannot.
Software cancellation runs tens of milliseconds behind reality;
hardware cancellation runs in the sub-millisecond range at the earcup itself.
The physics of that difference are real and we do not hide them.

What Susturucu *can* do is meaningful for one specific class of noise:
**periodic, stationary sounds** — engine drones, HVAC hum, rail noise, fan noise.
Sounds that are the same shape, the same frequency, over and over.
For those sounds, a phone you already own can do something real.

That is the honest scope of this project. We built it because
the scope is honest, not because it is unlimited.

---

## Download

A debug build APK is available in [`releases/`](./releases/) for direct sideloading.

> **Note:** This is a debug build signed with a debug key — suitable for testing,
> not for production use. To install: enable *Unknown sources* (or *Install unknown apps*)
> in your Android settings, then open the APK on your device.

If you prefer to build from source, see the [Building](#building) section below.

---

## How It Works

Susturucu is not a machine learning model. It does not require training data,
it does not phone home, and it does not get better by watching you.
It is a classical DSP pipeline, running entirely on your device, in native C++.

### 1. Latency Calibration (Cross-Correlation)

Every Android device has a different audio round-trip time.
A cheap phone from 2018 and a flagship from last year can differ by 30–80 ms.
If you do not know your exact delay *D*, you cannot cancel anything —
you will be playing the anti-noise at the wrong moment and making things worse.

On first launch, Susturucu plays an inaudible calibration click through your headphone output
and listens for it via the microphone. It then runs a **cross-correlation** between
the transmitted and received signals to find the sample offset — the exact number
of audio frames that separate what leaves the speaker from what arrives at the mic.

This value *D* is stored per-device. Every subsequent cancellation decision
looks exactly *D* samples into the past.

### 2. VSS-LMS Adaptive Filter

The core of Susturucu is a **Variable Step-Size Least Mean Squares (VSS-LMS)** adaptive filter.

LMS is a simple, elegant algorithm from 1960. It listens to a reference signal (the microphone),
maintains a set of filter coefficients, and continuously adjusts those coefficients
to minimize the difference between what it predicts and what it hears.
Variable step-size means the step it takes on each update is proportional to
how wrong it was — large corrections when the estimate is far off, small corrections
when it has converged. This makes it stable without being slow.

No training. No model weights. No cloud. Just arithmetic, running in real time,
on every audio frame.

### 3. Crest Factor Guard (Anti-Transient Shield)

LMS works on periodic, stationary noise. It does not work on transients —
sudden, sharp, non-repeating sounds like a cough, a door slamming, a car horn.

The problem with transients is not just that the filter cannot cancel them.
The problem is that if the filter *tries* to cancel them and gets it wrong,
it plays a ghost sound into your ear a few milliseconds late.
That is worse than doing nothing.

Susturucu solves this with a **Crest Factor watchdog**.
The crest factor is the ratio of a signal's peak amplitude to its RMS average.
Stationary noise has a low crest factor — it is consistently loud.
A transient has a very high crest factor — it spikes far above the average.

When the watchdog detects a sudden crest factor spike, it freezes the filter
and outputs silence — not the anti-noise, silence.
It then waits for the signal to return to stationary before resuming.

The result: the filter engages on drone and hum, steps back for coughs and horns,
and never makes a bad sound worse.

### 4. Output Routing

The anti-noise signal is sent to a single channel (mono mix) rather than both.

Sending it to both channels would require perfect stereo phase alignment —
a hard calibration problem on consumer hardware where cup geometry,
driver position, and fit all vary.
Single-channel output keeps the cancellation predictable and avoids
introducing phase artifacts into audio playing on the other channel.

The active channel is configurable in settings.

---

## Architecture

```
[Flutter UI Layer]
        │
        ↓ MethodChannel / FFI
[C++ Native Engine — libsusturucu.so]
        │
        ├── OboeAudioEngine
        │     ├── PerformanceMode::LowLatency
        │     └── SharingMode::Exclusive
        │
        ├── LatencyCalibrator
        │     ├── Plays inaudible calibration pulse
        │     ├── Cross-correlation on mic input
        │     └── Stores hardware delay D (samples)
        │
        ├── VSSLMSFilter
        │     ├── Reference: mic input (delayed by D)
        │     ├── Adaptive coefficients: N taps
        │     ├── Variable step size: μ = f(error²)
        │     └── Output: anti-noise frame
        │
        └── CrestFactorGuard
              ├── Rolling RMS window
              ├── Peak tracker
              ├── Crest ratio threshold
              └── Gate: pass anti-noise or pass silence

[Android Audio HAL]
        │
        └── Single channel output → headphone jack / BT
```

---

## What Susturucu Cannot Do

This section matters as much as the one above.

**Susturucu cannot cancel:**
- Non-periodic noise (conversation, music from another room, random impacts)
- Noise that arrives faster than your device's audio round-trip time
- High-frequency noise above ~4 kHz (the filter length would need to be impractically long)
- Anything that changes faster than the LMS filter can adapt

**Susturucu is not:**
- A replacement for ANC headphones
- Effective for audiophile listening (it routes anti-noise to your output channel)
- Guaranteed to work on all hardware combinations
- Safe to use in environments where you need to hear alarms or traffic

Read the [LIMITATIONS.md](./docs/LIMITATIONS.md) before using Susturucu in any situation
where mishearing something matters.

---

## File Structure

```
susturucu/
├── README.md                              ← This file
├── releases/
│   └── susturucu-debug.apk               ← Debug build for sideloading
├── docs/
│   ├── LIMITATIONS.md                     ← Honest scope boundaries
│   ├── CALIBRATION.md                     ← How the latency measurement works
│   └── DSP_REFERENCE.md                   ← VSS-LMS and Crest Factor math
├── android/
│   ├── app/
│   │   ├── build.gradle                   ← ABI filters: arm64-v8a, armeabi-v7a, x86, x86_64
│   │   └── src/main/
│   │       ├── AndroidManifest.xml
│   │       ├── cpp/
│   │       │   ├── CMakeLists.txt
│   │       │   ├── oboe_engine.cpp        ← Oboe audio stream (LowLatency + Exclusive)
│   │       │   ├── oboe_engine.h
│   │       │   ├── latency_calibrator.cpp ← Cross-correlation calibration
│   │       │   ├── latency_calibrator.h
│   │       │   ├── vss_lms_filter.cpp     ← VSS-LMS adaptive filter
│   │       │   ├── vss_lms_filter.h
│   │       │   ├── crest_factor_guard.cpp ← Transient detection gate
│   │       │   ├── crest_factor_guard.h
│   │       │   └── susturucu_jni.cpp      ← JNI bridge to Flutter/Java
│   │       ├── java/com/scubafantasizer/susturucu/
│   │       │   ├── MainActivity.kt        ← Minimal Kotlin host
│   │       │   └── AudioEngine.kt         ← Audio engine Kotlin wrapper
│   │       └── res/
│   │           └── layout/
│   │               └── activity_main.xml
│   └── build.gradle
└── flutter_ui/                            ← Flutter frontend (optional)
    ├── lib/main.dart
    └── pubspec.yaml
```

---

## Build Requirements

| Component        | Version / Notes                                      |
|------------------|------------------------------------------------------|
| Android Studio   | Hedgehog (2023.1.1) or newer                         |
| NDK              | r25c or newer                                        |
| CMake            | 3.22+                                                |
| Min SDK          | API 21 (Android 5.0 — Lollipop)                      |
| Target SDK       | API 34                                               |
| Oboe             | 1.8.x (fetched via CMake FetchContent)               |
| ABI Targets      | arm64-v8a, armeabi-v7a, x86, x86_64                  |
| Flutter          | 3.x (optional, for UI layer only)                    |

---

## Building

```bash
git clone https://github.com/scubafantasizer/Susturucu
cd Susturucu/android
./gradlew assembleRelease
# APK will be at: app/build/outputs/apk/release/app-release.apk
```

For Flutter UI variant:
```bash
cd Susturucu/flutter_ui
flutter build apk --release --split-per-abi
```

---

## Permissions Required

| Permission               | Reason                                      |
|--------------------------|---------------------------------------------|
| `RECORD_AUDIO`           | Microphone access for noise reference signal |
| `MODIFY_AUDIO_SETTINGS`  | Request exclusive audio stream mode          |

No internet permission. No location. No storage. No analytics.
The app does not communicate with anything outside your device.

---

## Contributing

Susturucu is an open question as much as it is a project.
The core DSP is working. What it needs is honest testing across hardware,
better calibration heuristics, and eventually a credible evaluation methodology.

Pull requests welcome. Issues more welcome — especially:
- Devices where calibration consistently fails
- Noise types where the filter makes things measurably worse
- Suggestions for the crest factor threshold (currently hardcoded at 4.0)

---

## Project Status

Active development. Early stage. No stable release yet.

A debug APK is available in [`releases/`](./releases/) for testing.
For production use, build from source using the instructions above.

---

## License

Copyright (C) 2026 scubafantasizer

This program is free software: you can redistribute it and/or modify
it under the terms of the **GNU General Public License v3** as published by
the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY — not even the implied warranty of fitness
for a particular purpose. See LICENSE for details.

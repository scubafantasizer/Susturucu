# DSP Reference — Susturucu

Technical reference for the signal processing pipeline.
Intended for contributors, auditors, and anyone who wants to
understand exactly what the numbers mean.

---

## 1. VSS-LMS Adaptive Filter

### Standard LMS Update Rule

Given a reference input vector **x**[n] of length N:

```
y[n]   = w[n]^T · x[n]        (filter output)
e[n]   = d[n] - y[n]           (error: desired minus output)
w[n+1] = w[n] + 2μ · e[n] · x[n]   (coefficient update)
```

For noise cancellation, `d[n]` is the microphone input (noise + desired signal),
and `x[n]` is the delayed reference (pure noise reference, delayed by D samples).

The filter output `y[n]` converges to estimate the noise component of `d[n]`.
The anti-noise signal sent to the headphone is `-y[n]`.

### Variable Step-Size (VSS) Modification

Fixed μ forces a trade-off: large μ → fast convergence, high misadjustment;
small μ → slow convergence, low misadjustment.

VSS-LMS resolves this by adapting μ each sample:

```
μ[n] = α · μ[n-1] + γ · e²[n]
μ[n] = clamp(μ[n], μ_min, μ_max)
```

Parameter defaults in `vss_lms_filter.cpp`:

| Parameter | Default  | Effect                                       |
|-----------|----------|----------------------------------------------|
| α         | 0.99     | Smooths step-size — prevents erratic jumps   |
| γ         | 1e-6     | Scales error² contribution to step update    |
| μ_min     | 1e-8     | Floor — prevents filter from going dead      |
| μ_max     | 0.5      | Ceiling — prevents instability               |
| N (taps)  | 384      | Filter memory depth (~8 ms at 48 kHz)        |

### Convergence Note

At 48 kHz with N=384, the filter can track noise components down to
approximately 48000/384 ≈ 125 Hz. Below 125 Hz, the filter does not
have enough taps to model the waveform. This is a real lower bound —
sub-bass rumble (< 125 Hz) will not be cancelled. Increasing N extends
the lower limit but costs proportionally more CPU.

---

## 2. Crest Factor Guard

The crest factor CF of a signal over a window W is:

```
RMS  = sqrt( (1/W) · Σ x²[i] )
CF   = peak / RMS
```

For a pure sine wave, CF = √2 ≈ 1.41.
For Gaussian white noise, CF ≈ 3.0–4.0.
For a sharp impulse (cough, impact), CF can exceed 10–30.

### Gate Logic

```
if CF > threshold:
    gated = true
    hold_counter = hold_samples

elif gated:
    hold_counter--
    if hold_counter == 0:
        gated = false

output = gated ? 0.0 : anti_noise
```

Default threshold: 4.0 (adjustable — lower values gate more aggressively).
Default hold: 960 samples = 20 ms at 48 kHz.

The hold period prevents the gate from toggling rapidly during a long transient
(e.g. a sustained cough), which would produce audible clicking artefacts.

---

## 3. Latency Calibration — Cross-Correlation

The cross-correlation R[lag] between transmitted pulse p[n] and recording r[n]:

```
R[lag] = Σ p[i] · r[i + lag]    for i = 0..P-1
```

Normalized form (bounded to [-1, 1]):

```
R_norm[lag] = R[lag] / sqrt( E_p · E_r[lag] )
```

where `E_p = Σ p²[i]` and `E_r[lag] = Σ r²[i+lag]`.

The hardware delay D is the lag at peak R_norm:

```
D = argmax_lag { R_norm[lag] }
```

### Calibration Reliability

A peak correlation above 0.5 is considered reliable.
Below 0.3, the result should be treated as suspect (environment too noisy
for calibration, or mic gain too low to detect the pulse).

The calibration pulse is a Ricker wavelet at 1 kHz, amplitude 0.003 (−50 dBFS),
duration 4 ms. It is inaudible to most adults in a normal environment.

---

## 4. Output Routing

Anti-noise is mixed to the **right channel only** (stereo index 1).
Left channel is always 0.0 — the phone's own media audio fills it
via the Android audio mixer at the HAL level.

Rationale: stereo anti-noise cancellation would require separate
phase calibration for left and right ear transducers, which varies
with headphone model and fit. Single-channel cancellation on a
known channel (right) is predictable and safe.

Users who want stronger effect: hold the right earcup toward the noise source.

---

## 5. Sample Rate and Buffer Size

All processing runs at 48 kHz, mono input, stereo output.

Oboe is requested in `PerformanceMode::LowLatency` + `SharingMode::Exclusive`.
On most post-2017 Android devices, this achieves bursts of 96–256 frames
(2–5 ms), which is sufficient for meaningful cancellation of frequencies
above ~200 Hz.

On older devices or those without ALSA low-latency support, Oboe falls back
to the normal audio session. Cancellation will still work but the window
of effectiveness narrows to lower frequencies only.

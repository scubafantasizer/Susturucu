# Limitations — Susturucu

This document exists because honest software tells you where it stops working.

---

## What Susturucu Can Cancel

Periodic, stationary, low-to-mid-frequency noise:

- HVAC / ventilation hum
- Electric motor drone (trains, buses, aircraft cabin at cruise)
- Fan noise (desk fans, laptop fans, server rooms)
- Low-frequency traffic rumble (distant, constant)
- Electrical 50/60 Hz hum

These sounds share a property: they repeat. The adaptive filter learns their
shape within a few hundred milliseconds and begins subtracting it.

---

## What Susturucu Cannot Cancel

**1. Non-periodic noise**
Conversation, music, random impacts, wind noise.
The VSS-LMS filter cannot learn a pattern that does not repeat.

**2. High-frequency noise (> ~4 kHz)**
With 384 filter taps at 48 kHz, the effective lower frequency limit of the
filter's memory is ~125 Hz. High-frequency components require more taps —
which cost proportionally more CPU and thermal budget. The current default is
a practical compromise for phone hardware.

**3. Noise arriving faster than the round-trip delay D**
If the noise source is closer to your ear than the microphone,
or if the device's audio latency is very high (> 150 ms on old hardware),
the anti-noise arrives late and may cause comb-filtering artefacts.
Calibration measures D — if D is unusually large, the app warns you.

**4. Transients (by design)**
Coughs, sneezes, car horns, door slams, dropped objects.
The Crest Factor Guard deliberately passes these through untreated.
This is correct behaviour — the alternative is worse.

---

## Hardware Constraints

**Bluetooth headphones:** Most Bluetooth audio codecs (SBC, AAC) add 100–200 ms
of encoding/decoding latency on top of the device's own audio latency.
This makes software ANC on BT headphones unreliable for most noise types.
aptX-LL and LC3 codecs reduce this significantly but compatibility is limited.
Wired headphones are strongly recommended.

**Microphone placement:** Susturucu uses the device's built-in microphone as the
noise reference. On most phones this is at the bottom edge — a reasonable
distance from the ear. If the dominant noise source is behind you, the
reference signal quality degrades.

**Exclusive mode:** On some manufacturer-modified Android builds (certain Xiaomi
MIUI versions, some Samsung OneUI configurations), `SharingMode::Exclusive`
may be denied by the audio HAL. Oboe falls back to `SharingMode::Shared`
automatically; this increases latency and reduces effectiveness.

---

## What This App Is Not

- Not a medical-grade hearing protection device
- Not a substitute for hearing protection in occupationally loud environments
- Not a replacement for hardware ANC headphones
- Not tested for safety in traffic or any environment where mishearing matters

If you need to be aware of your surroundings, do not use noise cancellation —
software or hardware.

---

## Known Issues

- Calibration can fail in very noisy environments (> 70 dB ambient).
  Move to a quieter space and recalibrate.
- The right-channel anti-noise may be audible as a faint inverted drone
  when no music is playing. This is the anti-noise signal itself —
  normal and expected.
- On devices with microphone AGC (Automatic Gain Control) that cannot be
  disabled, the reference signal amplitude varies and the filter converges
  more slowly. Some Xiaomi MIUI builds have non-disableable AGC.

"""What the ear was taught to read: the one place where it is written down.

The training (sound.py), the tool that sets the 8-bit ranges (make_chip_files.py) and the toy (main/ear_sound.h, made here)
all take it from this file, so that the toy cannot hear with other bands than the ear was taught with.

    python tools/ear_sound.py            writes main/ear_sound.h
"""
import json
import zlib
from pathlib import Path

import numpy as np

SPEC = {
    "sample_rate": 16000,     # of the sound
    "frame": 400,             # samples looked at together (25 ms)
    "hop": 160,               # samples from one frame to the next (10 ms)
    "fft": 512,               # points of the spectrum
    "bands": 80,              # what comes out of a frame
    "pre_emphasis": 0.97,     # how much of the sample before is taken off
    "window_power": 0.85,     # a Hann window to this power (Povey's)
    # The mel scale NVIDIA taught the ear with (Slaney's): even steps up to a corner, even ratios above it.
    "mel_corner_hz": 1000.0, "mel_steps_to_corner": 15, "mel_ratio": 6.4, "mel_steps_of_ratio": 27,
}


def fingerprint(spec=SPEC):
    """A number that changes with anything above. The ear's weights carry it, and so does main/ear_sound.h."""
    return zlib.crc32(json.dumps(spec, sort_keys=True).encode())


def window(spec=SPEC):
    n = np.arange(spec["frame"])
    return (0.5 - 0.5 * np.cos(2 * np.pi * n / (spec["frame"] - 1))) ** spec["window_power"]


def band_edges(spec=SPEC):
    """bands + 2 frequencies in Hz: band b rises from edge b to edge b + 1 and falls to edge b + 2."""
    corner, steps = spec["mel_corner_hz"], spec["mel_steps_to_corner"]
    one = np.log(spec["mel_ratio"]) / spec["mel_steps_of_ratio"]
    top = steps + np.log(spec["sample_rate"] / 2 / corner) / one
    at = np.linspace(0.0, top, spec["bands"] + 2)
    return np.where(at < steps, at * corner / steps, corner * np.exp((at - steps) * one))


def bank(spec=SPEC, hz=None):
    """[bands, fft / 2]: how much of each point of the spectrum goes into each band. hz: where the points lie."""
    f = np.arange(spec["fft"] // 2) * spec["sample_rate"] / spec["fft"] if hz is None else hz
    e = band_edges(spec)
    up = (f[None] - e[:-2, None]) / (e[1:-1] - e[:-2])[:, None]
    down = (e[2:, None] - f[None]) / (e[2:] - e[1:-1])[:, None]
    return np.clip(np.minimum(up, down), 0, None)


def features(audio, spec=SPEC):
    """Sound (-1..1) -> [1, bands, frames], each band scaled over the clip."""
    size, hop = spec["frame"], spec["hop"]
    x = np.asarray(audio, np.float64) * 32768
    frames, first = (len(x) + hop // 2) // hop, (size - hop) // 2
    x = np.pad(x, (first, size + hop), mode="symmetric")
    x = np.stack([x[t * hop:t * hop + size] for t in range(frames)])
    x = x - x.mean(1, keepdims=True)
    x = np.concatenate([x[:, :1] * (1 - spec["pre_emphasis"]), x[:, 1:] - spec["pre_emphasis"] * x[:, :-1]], 1) * window(spec)
    power = np.abs(np.fft.rfft(x, spec["fft"])[:, :-1]) ** 2
    y = np.log(np.maximum(power @ bank(spec).T, np.finfo(np.float32).eps))
    return (((y - y.mean(0)) / (y.std(0) + 1e-5)).T[None]).astype(np.float32)


def header(spec=SPEC):
    real = lambda v: float(np.float32(v)).hex() + "f"
    many = lambda items: ",\n".join("    " + ", ".join(items[i:i + 8]) for i in range(0, len(items), 8))
    b = bank(spec).astype(np.float32)
    first = [int(np.flatnonzero(row)[0]) for row in b]            # a band without a single point would be no band: this then stops
    last = [int(np.flatnonzero(row)[-1]) for row in b]
    weights = [real(v) for row, i, j in zip(b, first, last) for v in row[i:j + 1]]
    return f"""// Made by tools/ear_sound.py, where the ear's training takes these numbers from too. Do not edit.
#pragma once
#include <stdint.h>

#define EAR_SAMPLE_RATE {spec['sample_rate']}
#define EAR_FRAME {spec['frame']}      // samples looked at together
#define EAR_HOP {spec['hop']}        // samples between frames
#define EAR_FFT {spec['fft']}
#define EAR_BANDS {spec['bands']}
#define EAR_SOUND_IS 0x{fingerprint(spec):08x}u
#define EAR_PRE_EMPHASIS {real(spec['pre_emphasis'])}

#ifdef EAR_SOUND_TABLES
static const EAR_SOUND_TABLES float ear_window[EAR_FRAME] = {{
{many([real(v) for v in window(spec)])}}};
// Band b: ear_band_points[b] points of the spectrum from ear_band_first[b], their weights one after another.
static const EAR_SOUND_TABLES int16_t ear_band_first[EAR_BANDS] = {{
{many([str(i) for i in first])}}};
static const EAR_SOUND_TABLES int16_t ear_band_points[EAR_BANDS] = {{
{many([str(j - i + 1) for i, j in zip(first, last)])}}};
static const EAR_SOUND_TABLES float ear_band_weights[{len(weights)}] = {{
{many(weights)}}};
#endif
"""


if __name__ == "__main__":
    out = Path(__file__).resolve().parents[1] / "main" / "ear_sound.h"
    out.write_text(header(), encoding="ascii")
    print(f"{out.name}: {SPEC['bands']} bands")

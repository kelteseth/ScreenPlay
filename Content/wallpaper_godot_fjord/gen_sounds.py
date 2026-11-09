# SPDX-License-Identifier: BSD-3-Clause
# Usage: python gen_sounds.py [ffmpeg]
# Synthesizes the crackling fire. The loop is built in the frequency domain and
# with events that wrap around, so it repeats without a seam. ffmpeg encodes it
# to Ogg.
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np

OUT = Path(__file__).parent / "sounds"
RATE = 44100
rng = np.random.default_rng(11)


def band_noise(n, low, high, tilt=0.0):
    # White noise limited to low..high Hz, with a 1/f^tilt slope. Filtering the
    # whole buffer in one FFT makes it wrap around seamlessly.
    spec = np.fft.rfft(rng.standard_normal(n))
    f = np.fft.rfftfreq(n, 1 / RATE)
    f[0] = 1.0
    gain = (f >= low) * (f <= high) / f ** (tilt / 2)
    edge = np.clip((f - low) / (low * 0.5 + 1), 0, 1) * np.clip((high - f) / (high * 0.5), 0, 1)
    out = np.fft.irfft(spec * gain * edge, n)
    return out / np.abs(out).max()


def lfo(n, cycles, phase=0.0):
    # A slow wave that fits the loop length a whole number of times.
    return 0.5 + 0.5 * np.sin(2 * np.pi * cycles * np.arange(n) / n + phase)


def fire(seconds=24):
    n = RATE * seconds
    roar = band_noise(n, 40, 500, 1.6) * (0.55 + 0.45 * lfo(n, 7) * lfo(n, 3, 1.0))
    hiss = band_noise(n, 2500, 9000) * 0.05 * (0.6 + 0.4 * lfo(n, 11, 2.0))
    out = roar * 0.35 + hiss
    # Crackles: short decaying bursts of filtered noise, some loud pops among many ticks.
    for _ in range(seconds * 9):
        start = rng.integers(n)
        length = int(RATE * rng.uniform(0.004, 0.03))
        tone = band_noise(length * 4, rng.uniform(800, 2500), rng.uniform(3000, 8000))[:length]
        burst = tone * np.exp(-np.arange(length) / (length * rng.uniform(0.12, 0.3)))
        level = rng.uniform(0.15, 0.5) if rng.random() > 0.08 else rng.uniform(0.7, 1.0)
        idx = (start + np.arange(length)) % n
        out[idx] += burst * level
    return out


def save(name, data, ffmpeg):
    data = data / np.abs(data).max() * 0.9
    pcm = (data * 32767).astype(np.int16)
    with tempfile.TemporaryDirectory() as tmp:
        wav_path = Path(tmp) / f"{name}.wav"
        with wave.open(str(wav_path), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(pcm.tobytes())
        subprocess.run([ffmpeg, "-y", "-loglevel", "error", "-i", str(wav_path), "-c:a", "libvorbis", "-q:a", "3",
                        str(OUT / f"{name}.ogg")], check=True)
    print("saved", name, flush=True)


ffmpeg = sys.argv[1] if len(sys.argv) > 1 else "ffmpeg"
OUT.mkdir(exist_ok=True)
save("fire", fire(), ffmpeg)

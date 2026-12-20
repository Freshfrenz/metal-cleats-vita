#!/usr/bin/env python3
"""The sounds of the radios (data/audio/radio_*.ogg), made from scratch:
a short club jingle and four pieces of muffled sports talk (a voice-like buzz
through changing vowel filters, as heard through a small speaker), each about
three seconds. The game plays them one after the other while a radio is on.

    python3 tools/make_radio.py data/audio
"""
import os
import subprocess
import sys
import tempfile
import wave

import numpy as np
from scipy.signal import butter, lfilter

SR = 22050
out_dir = sys.argv[1] if len(sys.argv) > 1 else "data/audio"
rng = np.random.default_rng(1958)


def radio_band(x):
    """A small speaker: 300 to 3400 Hz, a little crunch and hiss."""
    b, a = butter(2, [300 / (SR / 2), 3400 / (SR / 2)], btype="band")
    y = lfilter(b, a, x)
    y = np.tanh(y * 2.2) / 2.2
    y += rng.normal(0, 0.012, len(y))
    return y


def save(name, x):
    x = x / (np.max(np.abs(x)) + 1e-9) * 0.8
    fade = int(0.03 * SR)
    x[:fade] *= np.linspace(0, 1, fade)
    x[-fade:] *= np.linspace(1, 0, fade)
    pcm = (x * 32767).astype(np.int16)
    with tempfile.NamedTemporaryFile(suffix=".wav", delete=False) as t:
        tmp = t.name
    with wave.open(tmp, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    out = os.path.join(out_dir, name + ".ogg")
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp, "-c:a", "libvorbis", "-q:a", "3", out], check=True)
    os.remove(tmp)
    print("wrote", out)


def jingle():
    """Da-da-da-DAAA: the club motif on a bright synth, with a drum hit."""
    t = np.arange(int(3.0 * SR)) / SR
    x = np.zeros_like(t)
    notes = [(0.0, 392.0, 0.22), (0.25, 440.0, 0.22), (0.5, 494.0, 0.22), (0.75, 587.3, 0.9),
             (1.75, 523.3, 0.2), (2.0, 587.3, 0.8)]
    for start, f, dur in notes:
        i0, n = int(start * SR), int(dur * SR)
        tt = np.arange(n) / SR
        env = np.minimum(1, tt / 0.01) * np.exp(-tt * 2.5)
        tone = np.sign(np.sin(2 * np.pi * f * tt)) * 0.5 + np.sin(2 * np.pi * 2 * f * tt) * 0.3 + np.sin(2 * np.pi * f * 1.5 * tt) * 0.2
        x[i0:i0 + n] += tone * env
    for start in (0.0, 0.75, 1.75, 2.0):
        i0, n = int(start * SR), int(0.15 * SR)
        tt = np.arange(n) / SR
        x[i0:i0 + n] += np.sin(2 * np.pi * 70 * tt) * np.exp(-tt * 30) * 1.2 + rng.normal(0, 0.3, n) * np.exp(-tt * 50)
    return radio_band(x)


VOWELS = [(730, 1090, 2440), (530, 1840, 2480), (270, 2290, 3010), (570, 840, 2410), (300, 870, 2240), (660, 1720, 2410)]


def formant(x, f, bw):
    r = np.exp(-np.pi * bw / SR)
    a = [1, -2 * r * np.cos(2 * np.pi * f / SR), r * r]
    return lfilter([1 - r], a, x)


def talk(seed, excited=False):
    """Someone talking fast about football: syllables, rising and falling pitch, pauses."""
    local = np.random.default_rng(seed)
    n = int(3.2 * SR)
    out = np.zeros(n)
    i = 0
    base = 125 if not excited else 160
    while i < n:
        if local.random() < 0.12:   # a breath between words
            i += int(local.uniform(0.08, 0.22) * SR)
            continue
        dur = int(local.uniform(0.09, 0.2) * SR)
        dur = min(dur, n - i)
        if dur <= 0:
            break
        tt = np.arange(dur) / SR
        pitch = base * (1 + 0.25 * np.sin(2 * np.pi * i / SR * 0.6)) * local.uniform(0.9, 1.15)
        phase = np.cumsum(np.full(dur, pitch / SR))
        src = (phase % 1.0) * 2 - 1                       # a buzz like vocal cords
        src += local.normal(0, 0.15, dur)                 # and some breath
        v = VOWELS[local.integers(len(VOWELS))]
        syl = sum(formant(src, f, 90 + k * 40) * g for k, (f, g) in enumerate(zip(v, (1.0, 0.6, 0.3))))
        env = np.sin(np.pi * np.minimum(tt / (dur / SR), 1)) ** 0.7
        out[i:i + dur] += syl * env * local.uniform(0.6, 1.0)
        i += dur + int(local.uniform(0.0, 0.03) * SR)
    if excited:   # a roar from the stadium under the commentator
        crowd = lfilter(*butter(2, [400 / (SR / 2), 1500 / (SR / 2)], btype="band"), rng.normal(0, 1, n))
        out += crowd * np.linspace(0.05, 0.4, n)
    return radio_band(out)


save("radio_0", jingle())
for k in range(4):
    save("radio_%d" % (k + 1), talk(100 + k, excited=(k == 3)))

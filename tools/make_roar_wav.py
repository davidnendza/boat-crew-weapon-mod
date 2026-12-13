"""Writes the example gun pack's roar: packs/.examples/dragon-guns/sounds/dragon_roar.wav, played on each shot of the
Dragon Cannon (sound=dragon_roar). Synthesised (no samples): a growling sawtooth that rises then falls, with a fast
flutter, breathy noise and a soft-clipped peak. 44.1 kHz mono 16-bit, about 1.4 s.

Usage: python make_roar_wav.py <out.wav>"""
import sys
import wave

import numpy as np

SR, DUR = 44100, 1.4
t = np.arange(int(SR * DUR)) / SR
rng = np.random.default_rng(7)


def lowpass(x, cutoff):                                               # as in make_boom_wav.py (a script, not importable)
    a = np.exp(-2 * np.pi * cutoff / SR)
    y = np.empty_like(x); acc = 0.0
    for i, v in enumerate(x):
        acc = (1 - a) * v + a * acc; y[i] = acc
    return y


pitch = 95 + 55 * np.sin(np.pi * np.clip(t / 1.1, 0, 1)) ** 0.7                 # 95 Hz up to 150 and back
pitch *= 1 + 0.06 * np.sin(2 * np.pi * 23 * t)                                  # the growl's flutter
phase = np.cumsum(pitch) / SR
saw = 2 * (phase % 1.0) - 1
voice = lowpass(lowpass(saw, 900), 1400)
breath = lowpass(rng.standard_normal(t.size), 1800) * 0.5
env = np.clip(t / 0.08, 0, 1) * np.exp(-np.clip(t - 0.6, 0, None) / 0.3)
x = (voice + breath * (0.4 + 0.6 * np.abs(np.sin(2 * np.pi * 23 * t)))) * env
x = np.tanh(2.2 * x / np.max(np.abs(x)))
x /= np.max(np.abs(x))
with wave.open(sys.argv[1], 'wb') as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
    w.writeframes((x * 0.85 * 32767).astype('<i2').tobytes())
print('wrote', sys.argv[1], '%.1f s' % DUR)

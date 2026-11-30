"""Writes sounds/organ.wav: one full-organ note (D4) that the mod pitches per shot to play a tune. Synthesised (no
samples): a plenum of 16', 8', 4', 2 2/3', 2' and a two-rank mixture, each rank a little detuned, a breathy pipe chiff
on the attack, about 0.6 s held, then released into a church-like reverb tail. 44.1 kHz mono 16-bit, about 3.2 s.

The note is D4 (293.66 Hz); the mod sets FMOD pitch 2^((midi - 62) / 12) for each note, so this must stay D4.

Usage: python make_organ_wav.py <out.wav>"""
import sys
import wave

import numpy as np

SR, DUR, HOLD = 44100, 3.2, 0.6
F0 = 293.66                                                            # D4, MIDI 62
t = np.arange(int(SR * DUR)) / SR
rng = np.random.default_rng(1704)                                      # the Toccata's traditional date


def lowpass(x, cutoff):
    a = np.exp(-2 * np.pi * cutoff / SR)
    y = np.empty_like(x); acc = 0.0
    for i, v in enumerate(x):
        acc = (1 - a) * v + a * acc; y[i] = acc
    return y


def rank(mult, gain, cents):
    """One pipe rank: a principal tone (harmonics falling off as 1/n^1.4), detuned by `cents`."""
    f = F0 * mult * 2 ** (cents / 1200)
    out = np.zeros_like(t)
    for n in range(1, 9):
        if f * n > 9000:
            break
        out += np.sin(2 * np.pi * f * n * t + rng.uniform(0, 2 * np.pi)) / n ** 1.4
    return gain * out


plenum = (rank(0.5, 0.55, -1.0) + rank(1, 1.0, 0.0) + rank(2, 0.6, 1.5) + rank(3, 0.3, -1.2) + rank(4, 0.35, 0.8)
          + rank(6, 0.15, -0.6) + rank(8, 0.12, 1.1))
env = np.clip(t / 0.03, 0, 1) * np.clip((HOLD + 0.08 - t) / 0.08, 0, 1)   # 30 ms speak, held, 80 ms release
dry = plenum * env
chiff = lowpass(rng.standard_normal(t.size), 2500) * np.exp(-t / 0.025) * 0.8   # the wind at the pipe mouths
dry += chiff * np.clip(t / 0.004, 0, 1)
dry /= np.abs(dry).max()

# church: a 2.6 s decaying, slightly darkening noise tail as the impulse response, mixed under the dry note
ir_t = np.arange(int(SR * 2.6)) / SR
ir = rng.standard_normal(ir_t.size) * np.exp(-ir_t / 0.55)
ir = lowpass(ir, 3200); ir[:int(SR * 0.02)] = 0                       # 20 ms before the first reflections
wet = np.fft.irfft(np.fft.rfft(dry, 2 * t.size) * np.fft.rfft(ir, 2 * t.size))[:t.size]
mix = dry + 0.55 * wet / np.abs(wet).max()
mix *= np.clip((DUR - t) / 0.4, 0, 1)                                 # fade the last 0.4 s
pcm = (mix / np.abs(mix).max() * 0.95 * 32767).astype('<i2')
with wave.open(sys.argv[1], 'wb') as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())
print('wrote', sys.argv[1], pcm.size / SR, 's')

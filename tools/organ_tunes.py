"""The Chicago Organ's medley, one entry per shot: the source for the kBallGame / kOde / kWedding tables in
src/wm_torp_looks.h, and an offline preview of how the gun plays it.

Notes are scientific pitch (C4 = middle C); 'A+B' is a chord (at most 4 notes). Sources (checked 2026-11-28, each by
two independent readers):
  Ball Game: Von Tilzer, Take Me Out to the Ball Game (1908) chorus in C, one note per syllable: J. Chambers' ABC
    (trillian.mit.edu) and a letter-name lead sheet agree on all 60 notes.
  Ode: Beethoven, Symphony No. 9, finale, the 'Ode to Joy' theme (bars A A' B A', 62 notes, one per note of the
    melody; written in C here and played in D, the symphony's key, which is also organ.wav's own pitch).
  Wedding: Mendelssohn, Wedding March Op. 61 No. 9, Mutopia 2198 (Dubois organ transcription), right-hand top line:
    the fanfare, theme A, strain B and the closing; everything after the fanfare is an octave lower than the score,
    so the pitched organ sample stays in a clean range.

Usage: python organ_tunes.py --c              print the C tables
       python organ_tunes.py --mid <out.mid> [kOde]  write a tune as a MIDI file (the organ plays sounds/organ/*.mid)
       python organ_tunes.py --preview <out.wav> [--organ ../sounds/organ.wav] [--voices 2]   (organs in the chorus)
"""
import sys

BALLGAME = ('C4 C5 A4 G4 E4 G4 D4 C4 C5 A4 G4 E4 G4 '
            'A4 G#4 A4 E4 F4 G4 A4 F4 D4 '
            'A4 A4 A4 B4 C5 D5 B4 A4 G4 '
            'E4 D4 C4 C5 A4 G4 E4 G4 D4 '
            'D4 C4 D4 E4 F4 G4 A4 '
            'A4 B4 C5 C5 C5 B4 A4 G4 F#4 G4 A4 B4 C5')
ODE = ('E4 E4 F4 G4 G4 F4 E4 D4 C4 C4 D4 E4 E4 D4 D4 '
       'E4 E4 F4 G4 G4 F4 E4 D4 C4 C4 D4 E4 D4 C4 C4 '
       'D4 D4 E4 C4 D4 E4 F4 E4 C4 D4 E4 F4 E4 D4 C4 D4 G3 '
       'E4 E4 F4 G4 G4 F4 E4 D4 C4 C4 D4 E4 D4 C4 C4')
_WED_FANFARE = 'C4 C4 C4 C4 C4 C4 C4 C4 C4 C4 C4 E4 E4 E4 E4 E4 E4 E4 E4 G4 G4 G4 G4 G4'
_WED_SCORE = ('C6 B5 F#5 A5 G5 F5 D5 C5 D5 G4 D5 E5 C5 E5 G5 C6 B5 F#5 A5 G5 F5 D5 C5 E5 D5 E5 D5 C5 '
              'C6 C6 C6 E6 D6 B5 G5 G5 C6 C6 E6 E6 D6 B5 G5 G5 E6 E6 G6 G6 F6 E6 D6 C#6 E6 D6 A5 C6 B5 G6 A6 B6 '
              'C7 B6 F#6 A6 G6 F6 A6 C6 E6 D6 E6 D6 C6')

NAMES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def midi(n):
    acc = n.count('#') - n.count('b')
    return 12 * (int(n.lstrip('ABCDEFG#b')) + 1) + NAMES[n[0]] + acc


def events(text, shift=0):
    return [[midi(n) + shift for n in tok.split('+')] for tok in text.split()]


TUNES = [('kBallGame', 'Take Me Out to the Ball Game', events(BALLGAME)),
         ('kOde', 'Ode to Joy', events(ODE, 2)),
         ('kWedding', 'the Wedding March', events(_WED_FANFARE) + events(_WED_SCORE, -12))]
MEDLEY = ['kOde']      # played round and round (2026-11-28 David: just Ode to Joy; Toccata dropped, Ball Game and Wedding March kept here for later)

for _, _, ev in TUNES:
    assert all(1 <= len(e) <= 4 for e in ev) and all(36 <= m <= 96 for e in ev for m in e)


def c_tables():
    out = []
    for cname, _, ev in TUNES:
        if cname not in MEDLEY:
            continue
        rows = ', '.join('{ %s }' % ', '.join(map(str, e)) for e in ev)
        out.append('static const unsigned char %s[][4] = { %s };' % (cname, rows))
    return '\n'.join(out)


def preview(path, organ, gap=0.25, burst=60, pause=2.0, voices=1, echo=0.08, echo_gain=0.8):
    """The medley as the guns play it: one entry per shot `gap` s apart, a pause after every `burst` shots; each extra
    organ plays the entry again `echo` s later per place in line (OrganNote / OrganEchoTick)."""
    import wave
    import numpy as np
    w = wave.open(organ); sr = w.getframerate(); x = np.frombuffer(w.readframes(w.getnframes()), '<i2') / 32768.0
    seq = [e for name in MEDLEY for cn, _, ev in TUNES if cn == name for e in ev]
    out = np.zeros(int(sr * (len(seq) * gap + len(seq) // burst * pause + 14))); t = 0.0
    for i, e in enumerate(seq):
        for m in e:
            r = 2 ** ((m - 62) / 12)
            y = np.interp(np.arange(0, len(x) - 1, r), np.arange(len(x)), x)
            for v in range(voices):
                s = int((t + v * echo) * sr); n = min(len(y), len(out) - s)
                out[s:s + n] += y[:n] * (0.3 if len(e) > 1 else 0.45) * (echo_gain if v else 1)
        t += gap + (pause if (i + 1) % burst == 0 else 0)
    out = out[:int((t + 4) * sr)]
    pcm = (out / np.abs(out).max() * 0.9 * 32767).astype('<i2')
    o = wave.open(path, 'wb'); o.setnchannels(1); o.setsampwidth(2); o.setframerate(sr); o.writeframes(pcm.tobytes())
    print('wrote', path, round(len(out) / sr, 1), 's,', len(seq), 'shots')


def write_mid(path, ev, ppq=480):
    """A tune as a format 1 MIDI file: one track, every entry a quarter note at 120 bpm, chords as notes together."""
    def vlq(v):
        b = [v & 0x7F]; v >>= 7
        while v:
            b.insert(0, 0x80 | (v & 0x7F)); v >>= 7
        return bytes(b)
    t = bytearray(b'\x00\xff\x51\x03\x07\xa1\x20')             # tempo: 500000 us a beat
    for e in ev:
        for k, m in enumerate(e):
            t += vlq(0) + bytes([0x90, m, 96])
        for k, m in enumerate(e):
            t += vlq(ppq if k == 0 else 0) + bytes([0x80, m, 0])
    t += b'\x00\xff\x2f\x00'
    data = b'MThd' + (6).to_bytes(4, 'big') + (1).to_bytes(2, 'big') + (1).to_bytes(2, 'big') + ppq.to_bytes(2, 'big')
    data += b'MTrk' + len(t).to_bytes(4, 'big') + bytes(t)
    open(path, 'wb').write(data)
    print('wrote', path, len(ev), 'entries')


if __name__ == '__main__':
    if '--mid' in sys.argv:
        i = sys.argv.index('--mid'); name = sys.argv[i + 2] if len(sys.argv) > i + 2 and not sys.argv[i + 2].startswith('-') else 'kOde'
        write_mid(sys.argv[i + 1], next(ev for cn, _, ev in TUNES if cn == name))
    if '--c' in sys.argv:
        print(c_tables())
    if '--preview' in sys.argv:
        org = sys.argv[sys.argv.index('--organ') + 1] if '--organ' in sys.argv else '../sounds/organ.wav'
        vo = int(sys.argv[sys.argv.index('--voices') + 1]) if '--voices' in sys.argv else 1
        preview(sys.argv[sys.argv.index("--preview") + 1], org, voices=min(vo, 3))   # kOrganVoices

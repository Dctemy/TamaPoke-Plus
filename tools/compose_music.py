#!/usr/bin/env python3
"""Writes songs.h: the battle theme and the victory fanfare, as 16th-note step tables for musicsynth.h.

The music is original (written for this project, CC BY-NC-SA like the rest of the code). Edit the
patterns below and rerun:  python3 tools/compose_music.py

Channel values per step: 0 = note off, 1..127 = MIDI note on, 255 = keep sounding.
Drum channel: 0 none, 1 kick, 2 snare, 3 hat, 4 crash.
"""
import os
import sys

BASE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(name):
    n = BASE[name[0]]
    i = 1
    while name[i] in "#b":
        n += 1 if name[i] == "#" else -1
        i += 1
    return 12 * (int(name[i:]) + 1) + n


def melody(notes, steps):
    out = []
    for name, dur in notes:
        out += [midi(name) if name != "-" else 0] + [255] * (dur - 1)
    assert len(out) == steps, (len(out), steps)
    return out


# ---------------------------------------------------------------- battle theme (E minor, 150 BPM, 16 bars)
LEAD = [
    # A: Em Em C D | Em G C B
    [("B5", 3), ("A5", 1), ("G5", 2), ("F#5", 2), ("E5", 4), ("G5", 2), ("F#5", 2)],
    [("E5", 2), ("G5", 2), ("B5", 4), ("E6", 4), ("D6", 2), ("B5", 2)],
    [("C6", 3), ("B5", 1), ("A5", 2), ("G5", 2), ("E5", 4), ("G5", 2), ("E5", 2)],
    [("F#5", 2), ("A5", 2), ("D6", 6), ("A5", 2), ("F#5", 2), ("A5", 2)],
    [("B5", 3), ("A5", 1), ("G5", 2), ("F#5", 2), ("E5", 4), ("B5", 2), ("G5", 2)],
    [("G5", 2), ("B5", 2), ("D6", 4), ("G6", 4), ("F#6", 2), ("D6", 2)],
    [("E6", 3), ("D6", 1), ("C6", 2), ("B5", 2), ("C6", 4), ("E6", 2), ("G6", 2)],
    [("F#6", 2), ("D#6", 2), ("B5", 4), ("A5", 2), ("F#5", 2), ("D#5", 2), ("F#5", 2)],
    # B: Am Am Em Em | C D B B
    [("A5", 4), ("C6", 2), ("E6", 4), ("C6", 2), ("A5", 2), ("C6", 2)],
    [("E6", 2), ("D6", 2), ("C6", 2), ("B5", 2), ("A5", 4), ("B5", 2), ("C6", 2)],
    [("B5", 4), ("E6", 2), ("G6", 4), ("E6", 2), ("B5", 2), ("G5", 2)],
    [("E6", 2), ("D6", 2), ("B5", 2), ("G5", 2), ("B5", 4), ("D6", 2), ("E6", 2)],
    [("C6", 2), ("E6", 2), ("G6", 4), ("E6", 2), ("C6", 2), ("G5", 2), ("E5", 2)],
    [("D6", 2), ("F#6", 2), ("A6", 4), ("F#6", 2), ("D6", 2), ("A5", 2), ("F#5", 2)],
    [("B5", 2), ("D#6", 2), ("F#6", 4), ("B6", 4), ("A6", 2), ("F#6", 2)],
    [("F#6", 2), ("D#6", 2), ("B5", 2), ("A5", 2), ("F#5", 2), ("D#5", 2), ("B4", 2), ("D#5", 2)],
]
# (root note of the bass, arpeggio root, minor?)  per bar
CHORDS = [("E2", "E4", 1), ("E2", "E4", 1), ("C2", "C4", 0), ("D2", "D4", 0),
          ("E2", "E4", 1), ("G2", "G4", 0), ("C2", "C4", 0), ("B1", "B4", 0),
          ("A1", "A4", 1), ("A1", "A4", 1), ("E2", "E4", 1), ("E2", "E4", 1),
          ("C2", "C4", 0), ("D2", "D4", 0), ("B1", "B4", 0), ("B1", "B4", 0)]


def battle():
    lead, harm, bass, drum = [], [], [], []
    for b, bar in enumerate(LEAD):
        lead += melody(bar, 16)
        broot, aroot, minor = CHORDS[b]
        bm = midi(broot)
        for s in range(16):
            bass.append((bm + 12 if s % 8 == 6 else bm) if s % 2 == 0 else 0)
        r = midi(aroot) - (12 if midi(aroot) > 66 else 0)
        tones = [r, r + (3 if minor else 4), r + 7]
        for s in range(16):
            harm.append([tones[0], tones[1], tones[2], tones[1]][s % 4])
        d = [0] * 16
        for s, v in ((0, 1), (2, 3), (4, 2), (6, 3), (8, 1), (10, 3), (11, 1), (12, 2), (14, 3)):
            d[s] = v
        if b % 8 == 7:  # fill at the end of each 8 bars
            d[12], d[13], d[14], d[15] = 2, 2, 2, 4
        drum += d
    return lead, harm, bass, drum, 256, 1600  # 1600 samples @16 kHz = 100 ms = 150 BPM 16ths


# ---------------------------------------------------------------- victory fanfare (C major, ~2 s)
def fanfare():
    n = 24
    lead = melody([("C5", 2), ("E5", 2), ("G5", 2), ("C6", 12), ("-", 6)], n)
    lead[-6] = 255  # let the last note ring a little, then stop
    lead = lead[:18] + [255] * 3 + [0] * 3
    harm = [0] * n
    for s in range(6, 21):
        harm[s] = [midi("E5"), midi("G5"), midi("C5"), midi("G5")][s % 4]
    for s in range(0, 6):
        harm[s] = [midi("C4"), 0][s % 2]
    bass = [0] * n
    for s, nm in ((0, "C3"), (2, "G2"), (4, "C3"), (6, "C2")):
        bass[s] = midi(nm)
    for s in range(7, 21):
        bass[s] = 255
    drum = [0] * n
    drum[0], drum[2], drum[4], drum[6] = 1, 2, 2, 4
    return lead, harm, bass, drum, n, 1440  # 90 ms steps



# ---------------------------------------------------------------- intro tune (C major, ~110 BPM, 16 bars, loops)
INTRO_LEAD = [
    [("E5", 4), ("G5", 4), ("C6", 6), ("B5", 2)],
    [("A5", 4), ("C6", 4), ("E6", 4), ("C6", 4)],
    [("A5", 4), ("C6", 4), ("F6", 6), ("E6", 2)],
    [("D6", 6), ("B5", 2), ("G5", 4), ("D5", 4)],
    [("E5", 4), ("G5", 4), ("C6", 6), ("D6", 2)],
    [("E6", 6), ("C6", 2), ("A5", 4), ("C6", 4)],
    [("D6", 4), ("F6", 4), ("A6", 4), ("F6", 2), ("D6", 2)],
    [("B5", 6), ("D6", 2), ("G6", 8)],
    [("F6", 4), ("E6", 4), ("C6", 4), ("A5", 4)],
    [("G5", 4), ("B5", 4), ("D6", 4), ("B5", 4)],
    [("E6", 6), ("B5", 2), ("G5", 4), ("B5", 4)],
    [("C6", 4), ("A5", 4), ("E6", 8)],
    [("A5", 4), ("C6", 4), ("F6", 4), ("A6", 4)],
    [("G6", 6), ("F6", 2), ("D6", 4), ("B5", 4)],
    [("C6", 8), ("E6", 4), ("G6", 4)],
    [("C6", 12), ("-", 4)],
]
# (bass root, chord root for the arpeggio, minor?) per bar: C Am F G | C Am Dm G | F G Em Am | F G C C
INTRO_CHORDS = [("C3", "C4", 0), ("A2", "A3", 1), ("F2", "F3", 0), ("G2", "G3", 0),
                ("C3", "C4", 0), ("A2", "A3", 1), ("D3", "D4", 1), ("G2", "G3", 0),
                ("F2", "F3", 0), ("G2", "G3", 0), ("E3", "E4", 1), ("A2", "A3", 1),
                ("F2", "F3", 0), ("G2", "G3", 0), ("C3", "C4", 0), ("C3", "C4", 0)]


def intro():
    lead, harm, bass, drum = [], [], [], []
    for b, bar in enumerate(INTRO_LEAD):
        lead += melody(bar, 16)
        broot, aroot, minor = INTRO_CHORDS[b]
        bm, r = midi(broot), midi(aroot)
        tones = [r, r + (3 if minor else 4), r + 7, r + 12]
        for s in range(16):
            bass.append(bm if s in (0, 8) else (255 if s < 8 or s > 8 else 0))
            harm.append(tones[(s // 2) % 4] if s % 2 == 0 else 255)
            drum.append(1 if s == 0 else (3 if s in (4, 12) else 0))
    return lead, harm, bass, drum, 256, 2182   # 2182 samples = 136 ms per 16th = 110 BPM


def emit(name, song):
    lead, harm, bass, drum, steps, step_samples = song
    out = []
    for ch, arr in (("LEAD", lead), ("HARM", harm), ("BASS", bass), ("DRUM", drum)):
        assert len(arr) == steps, (name, ch, len(arr), steps)
        body = ",".join(str(v) for v in arr)
        out.append("static const uint8_t %s_%s[%d] = {%s};" % (name, ch, steps, body))
    out.append("static const msyn::Song SONG_%s = {{%s_LEAD, %s_HARM, %s_BASS, %s_DRUM}, %d, %d};\n"
               % (name, name, name, name, name, steps, step_samples))
    return "\n".join(out)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "songs.h")
    text = ("// Generated by tools/compose_music.py - do not edit by hand (edit the script and rerun it).\n"
            "#pragma once\n#include \"musicsynth.h\"\n\n"
            + emit("BATTLE", battle()) + "\n" + emit("WIN", fanfare()) + "\n" + emit("INTRO", intro()))
    with open(path, "w") as f:
        f.write(text)
    print("wrote", os.path.normpath(path))


if __name__ == "__main__":
    main()

"""Melody: chord tones on strong beats, interval/duration weights, dotted-8th rhythms,
motif repeat, and breath-aware 4-bar phrasing (bar 4 leaves space)."""
from .theory import QUALITIES, SCALES, degree_root_pc
from .progression import wchoice

REG_LO, REG_HI = 67, 84        # G4..C6
CENTER = 74


def _chord_at(chords, t):
    for c in chords:
        if c.start <= t < c.start + c.length:
            return c
    return chords[-1]


def _chord_tone_pcs(c, tonic_pc):
    r = degree_root_pc(c.degree, tonic_pc)
    return {(r + iv) % 12 for iv in QUALITIES[c.quality]}


def _snap(p, allowed_pcs):
    for d in (0, 1, -1, 2, -2, 3, -3):
        if (p + d) % 12 in allowed_pcs:
            return p + d
    return p


def _fold(p):
    while p > REG_HI:
        p -= 12
    while p < REG_LO:
        p += 12
    return p


def _bar_rhythm(rng, prof):
    """One bar (4 beats) of (onset, dur). Leans on 8ths + dotted 8ths."""
    m = prof['melody']
    w = {0.5: m['durations_beats']['0.5'], 0.75: m['durations_beats']['0.75'] * 1.4 * m['dotted_bias'],
         0.25: m['durations_beats']['0.25'], 1.0: m['durations_beats']['1.0'] + 0.04,
         1.5: m['durations_beats']['longer'] * 0.6}
    out, pos = [], 0.0
    while pos < 4 - 1e-6:
        opts = {d: wt for d, wt in w.items() if pos + d <= 4 + 1e-6}
        # 16ths come in pairs so the grid stays readable
        d = wchoice(rng, opts) if opts else 4 - pos
        rest = rng.random() < 0.08 and pos > 0
        out.append((pos, d, rest))
        pos += d
    return out


def _interval(rng, prof):
    m = prof['melody']
    w = dict(m['interval_weights'])
    w['0'] = w.get('0', 0) * m['repeat_bias']
    w['±7'] = w.get('±7', 0) * m['fifth_bias']
    w['octave+'] = w.get('octave+', 0) * 0.35          # skyline data over-counts octave jumps
    k = wchoice(rng, w)
    if k == '0':
        return 0
    if k == 'octave+':
        return rng.choice([-12, 12])
    return int(k[1:]) * rng.choice([-1, 1])


def generate(rng, prof, chords, tonic_pc, phrygian=False, humanize=False):
    has_bII = any(c.degree == 'bII' for c in chords)
    scale = SCALES['phrygian' if (phrygian or has_bII) else 'minor']
    scale_pcs = {(tonic_pc + s) % 12 for s in scale}
    total_bars = int(round((chords[-1].start + chords[-1].length) / 4))
    ct_prob = prof['melody']['strong_beat_chord_tone_prob']

    motif = _bar_rhythm(rng, prof)
    motif_b = _bar_rhythm(rng, prof) if rng.random() < 0.5 else motif
    first_contour = None                            # intervals of bar 1, replayed in bar 3

    notes = []
    prev = CENTER + rng.choice([-3, 0, 2])
    for bar in range(total_bars):
        pos_in_phrase = bar % 4
        if pos_in_phrase == 3:                      # breath: short phrase ending, then space
            rhythm = [(0.0, 1.5, False), (1.5, 0.5, False), (2.0, 2.0, True)] if rng.random() < 0.5 \
                else [(0.0, 0.75, False), (0.75, 0.75, False), (1.5, 1.0, False), (2.5, 1.5, True)]
        elif pos_in_phrase == 1:
            rhythm = motif_b
        else:
            rhythm = motif

        bar_intervals = []
        replay = pos_in_phrase == 2 and first_contour is not None
        for j, (on, dur, rest) in enumerate(rhythm):
            if rest:
                continue
            t = bar * 4 + on
            c = _chord_at(chords, t)
            cts = _chord_tone_pcs(c, tonic_pc)
            strong = abs(on % 2) < 1e-6
            last_note = pos_in_phrase == 3 and all(r[2] for r in rhythm[j + 1:])

            if replay and j < len(first_contour):
                p = prev + first_contour[j]
            else:
                p = prev + _interval(rng, prof)
            p = _fold(p)
            if last_note or (strong and rng.random() < ct_prob):
                # nearest chord tone (phrase ends prefer root / 3rd)
                cand = [q for q in range(p - 6, p + 7) if q % 12 in cts]
                if last_note:
                    r = degree_root_pc(c.degree, tonic_pc)
                    stable = [q for q in cand if (q - r) % 12 in (0, 3, 4)]
                    cand = stable or cand
                p = min(cand, key=lambda q: abs(q - p) + rng.random()) if cand else p
            else:
                p = _snap(p, scale_pcs)
            p = _fold(p)
            bar_intervals.append(p - prev)
            vel = 100 if not humanize else max(1, min(127, 100 + rng.randint(-10, 8)))
            notes.append((p, t, dur * 0.95, vel))
            prev = p
        if pos_in_phrase == 0:
            first_contour = bar_intervals
    return notes

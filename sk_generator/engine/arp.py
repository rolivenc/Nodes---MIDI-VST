"""Arp: rate, contour, octave span, 3-against-4 option. Follows the chords.

Like Rafael's own arp files, one rhythm/contour template is picked per progression and the
notes are swapped per chord.
"""
from .theory import QUALITIES, degree_root_pc
from .progression import wchoice

RATE_BEATS = {'1/16': 0.25, '1/8': 0.5, '1/8T': 1 / 3, 'dotted 1/8': 0.75, '1/4': 1.0, '1/16T': 1 / 6}


def _pool(chord, tonic_pc, octave_span, base):
    root = degree_root_pc(chord.degree, tonic_pc)
    pcs = {(root + iv) % 12 for iv in QUALITIES[chord.quality]}
    if chord.quality not in ('sus4', '7sus4', 'dim', 'm7b5', 'aug'):
        pcs.add((root + 2) % 12)                    # chord tones + add9
    top = base + int(round(12 * octave_span))
    return [p for p in range(base, top + 1) if p % 12 in pcs]


def _sequence(contour, L, steps):
    """Index sequence (into an ascending pool of length L) for `steps` notes."""
    if L <= 1:
        return [0] * steps
    seq = []
    if contour == 'up':
        seq = [i % L for i in range(steps)]
    elif contour == 'updown':
        cyc = list(range(L)) + list(range(L - 2, 0, -1))
        seq = [cyc[i % len(cyc)] for i in range(steps)]
    elif contour == 'zigzag':                       # up 2, down 1 ... then back down
        up = []
        i = 0
        while i + 2 < L:
            up += [i, i + 2, i + 1]
            i += 1
        up += [L - 1]
        cyc = up + [L - 2 - j for j in range(0, L - 2, 2)]
        seq = [cyc[i % len(cyc)] for i in range(steps)]
    elif contour == 'three':                        # 3-note cells over a 4-grid, cells climb
        cell = [2, 0, 1] if L > 3 else [1, 0, 1]
        n_cells = (steps + 2) // 3
        span = max(L - 3, 1) if L > 3 else 0
        for c in range(n_cells):
            shift = (c % (span * 2)) if span else 0
            shift = shift if shift <= span else 2 * span - shift
            seq += [min(L - 1, shift + x) for x in cell]
        seq = seq[:steps]
    return seq


def generate(rng, prof, chords, tonic_pc, rate=None, contour=None, octave_span=None,
             base=None, humanize=False):
    a = prof['arp']
    rate = rate or wchoice(rng, a['rate_weights'])
    step = RATE_BEATS.get(rate, 0.25)
    octave_span = octave_span or a['octave_span']
    if contour is None:
        t = prof['style']
        contour = wchoice(rng, {'zigzag': 0.45, 'updown': 0.2, 'up': 0.2 - 0.1 * t, 'three': 0.05 + 0.15 * t})
    if base is None:
        base = 55 + rng.choice([0, 2, 3, 5])        # around G3-C4
    gate = 0.85

    notes = []                                      # (pitch, start, dur, vel)
    for c in chords:
        pool = _pool(c, tonic_pc, octave_span, base)
        n_steps = int(round(c.length / step))
        seq = _sequence(contour, len(pool), n_steps)
        for i, idx in enumerate(seq):
            vel = 100
            if contour == 'three':
                vel = 112 if i % 3 == 0 else 88
            if humanize:
                vel = max(1, min(127, vel + rng.randint(-8, 8)))
            notes.append((pool[idx], c.start + i * step, step * gate, vel))
    return notes, {'rate': rate, 'contour': contour, 'octave_span': round(octave_span, 2)}

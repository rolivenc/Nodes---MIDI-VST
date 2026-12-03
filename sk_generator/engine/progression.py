"""Progression engine v0.2.

Structure first, then chords:
  * FORM: 'loop'     -> a 2-4 chord cell repeated to fill the bars (optional turnaround on the last pass)
          'anchored' -> a longer walk that keeps returning to a home chord (like 07_SK_Fm_breakdown:
                        VI - VII - VI - i - III - VI - VII)
  * One steady chord rate per progression.
  * One colour (quality) per degree for the whole progression.
  * Never the same root twice in a row.
  * Pad-friendly qualities only (no power chords / plain sus / dominant 7 on III, etc.).
"""
from dataclasses import dataclass, field

from .theory import QUALITIES, EXTENDED, quality_fits_degree


@dataclass
class Chord:
    degree: str
    quality: str
    start: float          # beats
    length: float         # beats
    locked: bool = False
    voicing: list = field(default_factory=list)   # MIDI pitches, filled by voicing.py


def wchoice(rng, weights):
    items = [(k, w) for k, w in weights.items() if w > 0]
    if not items:
        raise ValueError('no positive weights')
    total = sum(w for _, w in items)
    r = rng.random() * total
    for k, w in items:
        r -= w
        if r <= 0:
            return k
    return items[-1][0]


# Degrees allowed in pads. vii / I are rare-to-wrong in your data; V only as a build turnaround.
PAD_DEGREES = ['i', 'bII', 'III', 'iv', 'v', 'VI', 'VII']
# Qualities allowed in pads, per degree family. 7sus4 only on VII / v.
PAD_QUALITIES = {'m', 'm7', 'm9', 'madd9', 'maj', 'maj7', 'maj9', 'add9', '6', 'm6'}
EXTRA_OK = {'VII': {'7sus4'}, 'v': {'7sus4'}, 'V': {'maj', '7'}}

# Your favourite moves get a boost on top of the learned transitions.
SIGNATURE = {('i', 'VI'): 1.4, ('VI', 'i'): 1.4, ('VI', 'iv'): 1.3, ('i', 'III'): 1.2, ('III', 'VI'): 1.2,
             ('iv', 'i'): 1.3, ('v', 'VI'): 1.3, ('VI', 'VII'): 1.15, ('VII', 'i'): 1.15,
             ('VI', 'bII'): 1.2, ('bII', 'iv'): 1.2}

SECTION_RATE = {          # beats per chord -> weight (one rate per progression)
    'intro':     {4: 0.7, 8: 0.3},
    'breakdown': {4: 0.75, 8: 0.25},
    'build':     {4: 0.5, 2: 0.5},
    'drop':      {4: 0.6, 2: 0.4},
}
SECTION_DEGREE_MULT = {
    'intro':     {'VII': 0.85},
    'breakdown': {'VI': 1.2, 'III': 1.15},
    'build':     {'VII': 1.2, 'v': 1.1},
    'drop':      {'i': 1.15, 'VI': 1.1, 'iv': 1.1},
}
DARK = {'i', 'iv', 'v', 'bII'}
BRIGHT = {'VI', 'III', 'VII'}


def degree_mult(degree, section, mood, tension, phrygian):
    m = SECTION_DEGREE_MULT.get(section, {}).get(degree, 1.0)
    if degree in DARK:
        m *= 1.0 + (0.5 - mood) * 0.8
    elif degree in BRIGHT:
        m *= 1.0 + (mood - 0.5) * 0.8
    if degree in ('v', 'VII', 'bII'):
        m *= 0.6 + tension * 0.8
    if degree == 'i':
        m *= 1.3 - tension * 0.6
    if degree == 'bII':
        m *= 12.0 if phrygian else 1.0
    return max(m, 0.0)


class _Ctx:
    def __init__(self, rng, prof, section, mood, tension, phrygian):
        self.rng = rng
        T = prof['transitions']
        self.mult = {d: degree_mult(d, section, mood, tension, phrygian) for d in PAD_DEGREES}
        self.T = {a: {b: T.get(a, {}).get(b, 0.0) * SIGNATURE.get((a, b), 1.0) for b in PAD_DEGREES}
                  for a in PAD_DEGREES}
        self.start = {d: prof['start_weights'].get(d, 0.0) * self.mult[d] for d in PAD_DEGREES}

    def nxt(self, prev, avoid=(), into=None):
        """Weighted next degree after `prev`, never repeating prev; optionally must lead `into`."""
        w = {}
        for d in PAD_DEGREES:
            if d == prev or d in avoid:
                continue
            v = (self.T[prev][d] if prev else self.start[d]) * self.mult[d]
            if into is not None:
                v *= (self.T[d].get(into, 0.0) + 0.03) if d != into else 0.0
            w[d] = v
        if not any(v > 0 for v in w.values()):
            w = {d: 1.0 for d in PAD_DEGREES if d != prev}
        return wchoice(self.rng, w)


def _make_cell(ctx, rng, n):
    """A loop cell of n distinct-neighbour degrees whose last chord leads back to the first."""
    best = None
    for _ in range(40):
        cell = [ctx.nxt(None)]
        for i in range(1, n):
            into = cell[0] if i == n - 1 else None
            avoid = (cell[0],) if i == n - 1 and n > 2 else ()
            cell.append(ctx.nxt(cell[-1], avoid=avoid, into=into))
        if len(set(cell)) == n or (n >= 4 and len(set(cell)) >= 3):
            # score: how natural the loop-back is
            s = ctx.T[cell[-1]].get(cell[0], 0) + rng.random() * 0.05
            if best is None or s > best[0]:
                best = (s, cell)
            if rng.random() < 0.5:
                break
    return best[1] if best else [ctx.nxt(None), ctx.nxt(None)]


def _anchored(ctx, rng, slots):
    """Walk that returns to a home chord every 2-3 slots (07_SK_Fm_breakdown shape)."""
    home = wchoice(rng, {'VI': 0.45, 'i': 0.4, 'iv': 0.15})
    seq = [home]
    since = 0
    while len(seq) < slots:
        prev = seq[-1]
        since = 0 if prev == home else since + 1
        if prev != home and rng.random() < (0.4 if since == 1 else 0.85):
            seq.append(home)
            continue
        seq.append(ctx.nxt(prev))
    # don't end on home (so the loop restarts on it), lead back into the first chord
    if slots > 2 and seq[-1] == home:
        seq[-1] = ctx.nxt(seq[-2], avoid=(home,), into=home)
    return seq


def choose_quality(rng, prof, degree, complexity):
    colors = prof['chord_colors'].get(degree) or {}
    allowed = PAD_QUALITIES | EXTRA_OK.get(degree, set())
    w = {}
    for q, p in colors.items():
        if q not in QUALITIES or q not in allowed or not quality_fits_degree(degree, q):
            continue
        k = (0.4 + complexity * 1.2) if q in EXTENDED else (1.6 - complexity * 1.2)
        if degree == 'i' and q in EXTENDED:
            k *= 0.8
        w[q] = p * max(k, 0.05)
    if not w:
        w = {'m' if degree.islower() else 'maj': 1.0}
    return wchoice(rng, w)


def _rate(rng, section, total_beats):
    opts = {r: w for r, w in SECTION_RATE.get(section, SECTION_RATE['intro']).items() if total_beats % r == 0}
    return wchoice(rng, opts or {4: 1.0})


def generate(rng, prof, bars=8, section='intro', mood=0.4, tension=0.4, complexity=0.6,
             phrygian=False, locks_by_bar=None, form=None):
    """locks_by_bar: {bar_index(0-based): (degree, quality_or_None)}"""
    locks_by_bar = locks_by_bar or {}
    ctx = _Ctx(rng, prof, section, mood, tension, phrygian)
    total = bars * 4
    rate = _rate(rng, section, total)
    if locks_by_bar and rate > 4:
        rate = 4                                    # locks are per bar
    slots = total // rate

    style = prof['style']
    if form is None:
        form = wchoice(rng, {'loop': 0.6, 'anchored': 0.4})
    if slots <= 2:
        form = 'loop'

    if form == 'loop':
        n = wchoice(rng, {2: 0.15 + 0.1 * style, 3: 0.1, 4: 0.75})
        n = min(n, slots)
        while slots % n:                            # cell must tile the bars
            n -= 1
        cell = _make_cell(ctx, rng, max(n, 2) if slots >= 2 else 1)
        degs = (cell * (slots // len(cell) + 1))[:slots]
        # turnaround on the last pass: swap the final chord for something that still leads home
        if slots >= 2 * len(cell) and len(cell) >= 3 and rng.random() < 0.35:
            alt = ctx.nxt(degs[-2], avoid=(degs[-1], cell[0]), into=cell[0])
            degs[-1] = alt
    else:
        degs = _anchored(ctx, rng, slots)

    # builds push into the drop
    if section == 'build' and slots >= 2 and rng.random() < 0.7:
        degs[-1] = wchoice(rng, {'VII': 0.55, 'V': 0.3, 'v': 0.15})
        if degs[-1] == degs[-2]:
            degs[-2] = ctx.nxt(degs[-3] if slots > 2 else None, avoid=(degs[-1],))

    # locks: override, then re-fit the unlocked neighbours
    locked_slots = {}
    for bar, (d, q) in locks_by_bar.items():
        s = bar * 4 // rate
        if 0 <= s < slots:
            locked_slots[s] = (d, q)
            degs[s] = d
    for s in locked_slots:
        for nb in (s - 1, s + 1):
            if 0 <= nb < slots and nb not in locked_slots:
                prev = degs[nb - 1] if nb > 0 else None
                into = degs[nb + 1] if nb + 1 < slots else None
                degs[nb] = ctx.nxt(prev, avoid=(into,) if into else (), into=into)

    # one colour per degree for the whole progression
    colour = {}
    for s, (d, q) in locked_slots.items():
        if q:
            colour[d] = q
    chords = []
    for i, d in enumerate(degs):
        if d not in colour:
            colour[d] = choose_quality(rng, prof, d, complexity)
        chords.append(Chord(d, colour[d], i * rate, rate, i in locked_slots))
    return chords, {'form': form, 'rate_beats': rate}

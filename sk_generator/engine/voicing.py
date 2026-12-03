"""Voicing v0.2: one texture per progression + real voice leading.

  * Texture (note count, doubled bass, spread) is chosen ONCE per progression.
  * Bass = root, kept between C2 and D3, moving to the nearest octave.
  * The first chord is built bass -> ~octave gap -> upper voices (Spread sets the gaps).
  * Every later chord moves each upper voice to a nearby chord tone (fewest semitones),
    keeping the third/defining tone, colour tones (7/9) and the top note's motion in your style.

Spread 0.0 = tight (upper voices close)   Spread 1.0 = deadmau5-wide (3-4 notes, 10-17 st gaps)
"""
import itertools
import math

from .theory import QUALITIES, degree_root_pc
from .progression import wchoice
from .blend import mix

BASS_LO, BASS_HI = 36, 50          # C2 .. D3
TOP_HI_TIGHT, TOP_HI_WIDE = 79, 88
FIRST_CANDIDATES = 80


def _roles(quality):
    """[(semitones mod 12, role)] — role is third / color / fifth / root / sus."""
    out = []
    for iv in QUALITIES[quality]:
        m = iv % 12
        if iv == 0:
            r = 'root'
        elif m in (3, 4):
            r = 'third'
        elif m in (6, 7, 8):
            r = 'fifth'
        elif m == 5:
            r = 'sus'
        else:                       # 2/14 (9th), 9 (6th), 10/11 (7ths)
            r = 'color'
        out.append((m, r))
    return out


def _texture(rng, prof, spread):
    v = prof['voicing']
    sp = v['spread']
    n = int(wchoice(rng, mix(sp['tight']['notes'], sp['wide']['notes'], spread)))
    double = spread < 0.6 and rng.random() < v['octave_doubled_bass_prob'] * (1 - spread)
    n_upper = max(3 if spread < 0.6 else 2, min(5, n - 1 - (1 if double else 0)))
    max_span = (30 + (sp['wide']['max_span'] - 30) * spread) * v['span_scale']
    return {'n_upper': n_upper, 'double': double, 'max_span': max_span,
            'top_hi': TOP_HI_TIGHT + (TOP_HI_WIDE - TOP_HI_TIGHT) * spread,
            'min_gap': 7 + 5 * spread}


def _bass(root_pc, prev_bass, center):
    hi = BASS_HI if prev_bass is not None else 47          # first chord starts low (C2..B2)
    opts = [p for p in range(BASS_LO, hi + 1) if p % 12 == root_pc]
    ref = prev_bass if prev_bass is not None else center
    return min(opts, key=lambda p: (abs(p - ref), p))


def _motion_logp(prev_top, top, pref):
    if prev_top is None:
        return 0.0
    d = abs(top - prev_top)
    p = pref.get(str(d) if d <= 3 else '4+', 0.03)
    if d > 5:
        p *= 0.4
    if d > 9:
        p *= 0.2
    return math.log(p)


def _mud(notes):
    """Seconds / clusters low in the register."""
    return sum(1 for a, b in zip(notes, notes[1:]) if b - a < 3 and a < 55) + \
        sum(1 for a, b in zip(notes, notes[1:]) if b - a < 5 and a < 48)


def _first(rng, chord, root_pc, bass, tex, spread, pref):
    roles = sorted(_roles(chord.quality), key=lambda r: {'third': 0, 'sus': 0, 'color': 1, 'fifth': 2, 'root': 3}[r[1]])
    k = tex['n_upper']
    chosen = (roles * 2)[:k] if len(roles) < k else roles[:k]
    floor = bass + (12 if tex['double'] else 0) + tex['min_gap'] - (12 if tex['double'] else 0)
    best = None
    for _ in range(FIRST_CANDIDATES):
        order = chosen[:]
        rng.shuffle(order)
        rank = {'root': 0, 'fifth': 1, 'third': 2, 'sus': 2, 'color': 3}
        order.sort(key=lambda r: rank[r[1]] + rng.random() * (1.6 - spread))
        ups, cur = [], max(floor, bass + 12 + (3 if tex['double'] else 0)) + rng.uniform(-2, 3)
        for i, (off, _) in enumerate(order):
            if i:
                g_tight = rng.uniform(2, 5)
                g_wide = rng.uniform(10, 17) * (1.0 - 0.45 * i / max(k - 1, 1))
                cur = ups[-1] + g_tight + (g_wide - g_tight) * spread
            p = math.ceil(cur)
            while p % 12 != (root_pc + off) % 12:
                p += 1
            ups.append(p)
        ups = sorted(set(ups))
        notes = [bass] + ([bass + 12] if tex['double'] else []) + ups
        span, top = notes[-1] - notes[0], notes[-1]
        s = -max(0, span - tex['max_span']) * 0.8 - max(0, top - tex['top_hi']) * 0.8
        s -= max(0, 62 - top) * 0.5
        s -= 1.5 * _mud(notes) + (0 if len(ups) == k else 2)
        s += rng.random() * 0.4
        if best is None or s > best[0]:
            best = (s, ups)
    return best[1]


def _lead(rng, chord, root_pc, bass, prev_ups, tex, pref):
    roles = _roles(chord.quality)
    pcs = {(root_pc + m) % 12: r for m, r in roles}
    defining = {pc for pc, r in pcs.items() if r in ('third', 'sus')}
    colors = {pc for pc, r in pcs.items() if r == 'color'}
    floor = bass + (15 if tex['double'] else tex['min_gap'])

    options = []
    for p in prev_ups:
        near = sorted((q for q in range(p - 6, p + 7) if q % 12 in pcs), key=lambda q: abs(q - p))
        options.append(near[:3] or [p])

    prev_top = prev_ups[-1]
    best = None
    for combo in itertools.product(*options):
        ups = sorted(combo)
        if len(set(ups)) < len(ups) or ups[0] < floor or ups[-1] > tex['top_hi'] + 2:
            continue
        got = {q % 12 for q in ups}
        if defining and not (got & defining):
            continue
        move = sum(abs(a - b) for a, b in zip(sorted(prev_ups), ups))
        s = -0.45 * move
        s += 1.6 * _motion_logp(prev_top, ups[-1], pref)
        s += 0.6 * len(got) + 0.5 * len(got & colors)
        s -= 0.5 * (len(ups) - len(got))                     # doubled pitch classes
        notes = [bass] + ([bass + 12] if tex['double'] else []) + ups
        s -= 1.5 * _mud(notes)
        s -= max(0, (notes[-1] - notes[0]) - tex['max_span']) * 0.6
        s += rng.random() * 0.35
        if best is None or s > best[0]:
            best = (s, ups)
    return best[1] if best else None


def voice_progression(rng, prof, chords, tonic_pc, spread):
    v = prof['voicing']
    tex = _texture(rng, prof, spread)
    pref = v['top_note_motion_pref']
    center = max(BASS_LO + 2, min(44, v['bass_center']))
    prev_bass, prev_ups, prev_deg = None, None, None
    seen = {}                                   # (prev degree, degree) -> voicing: loops repeat identically
    for c in chords:
        key = (prev_deg, c.degree, c.quality)
        if key in seen and prev_deg is not None:
            c.voicing = list(seen[key])
            prev_bass, prev_ups, prev_deg = c.voicing[0], c.voicing[1 + (1 if tex['double'] else 0):], c.degree
            continue
        root_pc = degree_root_pc(c.degree, tonic_pc)
        bass = _bass(root_pc, prev_bass, center)
        ups = _lead(rng, c, root_pc, bass, prev_ups, tex, pref) if prev_ups else None
        if ups is None:
            ups = _first(rng, c, root_pc, bass, tex, spread, pref)
        c.voicing = [bass] + ([bass + 12] if tex['double'] else []) + ups
        if prev_deg is not None:
            seen[key] = c.voicing
        prev_bass, prev_ups, prev_deg = bass, ups, c.degree
    return tex

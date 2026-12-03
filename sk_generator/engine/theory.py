"""Music theory basics: note names, degrees, chord-quality interval sets, scales."""

NOTE_NAMES = ['C', 'C#', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B']
_ALIASES = {'DB': 1, 'D#': 3, 'GB': 6, 'G#': 8, 'A#': 10, 'CB': 11, 'FB': 4, 'E#': 5, 'B#': 0}

# Degrees the engine generates, in a minor-key frame (semitones above the minor tonic).
DEGREE_OFFSETS = {
    'i': 0, 'bII': 1, 'III': 3, 'iv': 5, 'v': 7, 'V': 7, 'VI': 8, 'VII': 10, 'vii': 10, 'I': 0,
}
CORE_DEGREES = list(DEGREE_OFFSETS)

# Chord qualities -> intervals from root (same vocabulary as analyze.py / the profile JSONs).
QUALITIES = {
    'maj': (0, 4, 7), 'm': (0, 3, 7), 'dim': (0, 3, 6), 'aug': (0, 4, 8), '5': (0, 7),
    'sus2': (0, 2, 7), 'sus4': (0, 5, 7), '7sus4': (0, 5, 7, 10),
    '7': (0, 4, 7, 10), 'maj7': (0, 4, 7, 11), 'm7': (0, 3, 7, 10), 'm7b5': (0, 3, 6, 10),
    'add9': (0, 4, 7, 14), 'madd9': (0, 3, 7, 14), 'maj9': (0, 4, 7, 11, 14), 'm9': (0, 3, 7, 10, 14),
    '6': (0, 4, 7, 9), 'm6': (0, 3, 7, 9),
}
# Which qualities count as "extended / coloured" (Complexity knob pushes toward these).
EXTENDED = {'maj7', 'm7', '7', 'add9', 'madd9', 'maj9', 'm9', '6', 'm6', '7sus4', 'm7b5'}
# Qualities that sound "minor-ish" vs "major-ish" — used to keep a degree's case consistent.
MINORISH = {'m', 'm7', 'm9', 'madd9', 'm6', 'dim', 'm7b5'}
MAJORISH = {'maj', 'maj7', 'maj9', 'add9', '7', '6', 'aug'}
NEUTRAL = {'5', 'sus2', 'sus4', '7sus4'}

SCALES = {
    'minor': (0, 2, 3, 5, 7, 8, 10),      # natural minor / aeolian
    'phrygian': (0, 1, 3, 5, 7, 8, 10),
}


def parse_key(name):
    """'F', 'Eb', 'C#', 'Fm', 'F min' -> pitch class of the minor tonic."""
    s = name.strip().replace('min', '').replace('Min', '').replace(' ', '')
    if s.endswith('m'):
        s = s[:-1]
    s = s[0].upper() + s[1:]
    if s in NOTE_NAMES:
        return NOTE_NAMES.index(s)
    if s.upper() in _ALIASES:
        return _ALIASES[s.upper()]
    raise ValueError(f'Unknown key: {name}')


def degree_root_pc(degree, tonic_pc):
    return (tonic_pc + DEGREE_OFFSETS[degree]) % 12


def chord_name(degree, quality, tonic_pc):
    root = NOTE_NAMES[degree_root_pc(degree, tonic_pc)]
    suffix = {'maj': '', 'm': 'm'}.get(quality, quality)
    return root + suffix


def chord_pcs(degree, quality, tonic_pc):
    """Pitch classes of the chord, ordered as listed in the quality (root first)."""
    r = degree_root_pc(degree, tonic_pc)
    return [(r + i) % 12 for i in QUALITIES[quality]]


def quality_fits_degree(degree, quality):
    """Upper-case degrees take major-ish/neutral qualities, lower-case take minor-ish/neutral."""
    if quality in NEUTRAL:
        return True
    if degree in ('i', 'iv', 'v', 'vii'):
        return quality in MINORISH
    return quality in MAJORISH


def midi_to_name(p):
    return f'{NOTE_NAMES[p % 12]}{p // 12 - 1}'

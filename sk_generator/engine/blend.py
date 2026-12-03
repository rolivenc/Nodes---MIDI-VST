"""Style knob: interpolate between the genre baseline (style=0) and Soundkiller (style=1) profiles.

The two JSONs don't share every block, so this builds one normalized "engine profile"
the rest of the engine reads from.
"""
import json
import os

from .theory import CORE_DEGREES

HERE = os.path.dirname(os.path.abspath(__file__))
PROFILE_DIR = os.path.join(os.path.dirname(HERE), 'profiles')


def load(name):
    with open(os.path.join(PROFILE_DIR, name), encoding='utf-8') as f:
        return json.load(f)


def normalize(d):
    d = {k: max(0.0, float(v)) for k, v in d.items()}
    t = sum(d.values())
    return {k: v / t for k, v in d.items()} if t > 0 else d


def mix(a, b, t):
    """Blend two weight dicts: (1-t)*a + t*b, then normalize."""
    keys = sorted(set(a) | set(b))       # sorted: set order changes per run and broke seeds
    return normalize({k: (1 - t) * a.get(k, 0.0) + t * b.get(k, 0.0) for k in keys})


def lerp(a, b, t):
    return a + (b - a) * t


def _is_uniform(row):
    vals = list(row.values())
    return len(vals) > 2 and max(vals) - min(vals) < 1e-6


# Known issue #1 in the handoff: V and I rows are uniform (no data). Until analyze.py is
# re-run with full counts, fall back to musically sensible rows.
FALLBACK_ROWS = {
    'V': {'i': 0.7, 'VI': 0.2, 'iv': 0.1},
    'I': {'i': 0.4, 'VI': 0.3, 'iv': 0.2, 'III': 0.1},
    'bII': {'III': 0.4, 'iv': 0.3, 'i': 0.3},
}


def _clean_transitions(trans):
    out = {}
    for deg in CORE_DEGREES:
        row = trans.get(deg)
        if row is None or _is_uniform(row):
            row = FALLBACK_ROWS.get(deg, {'i': 1.0})
        out[deg] = normalize({k: v for k, v in row.items() if k in CORE_DEGREES})
    return out


def _core_only(weights):
    return normalize({k: v for k, v in weights.items() if k in CORE_DEGREES})


def build_profile(style=1.0):
    """style: 0.0 = genre baseline, 1.0 = Soundkiller."""
    sk = load('soundkiller_melodic_dubstep_profile.json')
    gb = load('genre_baseline_profile.json')
    t = max(0.0, min(1.0, style))

    sk_tr = _clean_transitions(sk['progression']['transitions'])
    gb_tr = _clean_transitions(gb['progression']['transitions'])

    colors = {}
    for deg in CORE_DEGREES:
        a = gb['chord_colors'].get(deg, {})
        b = sk['chord_colors'].get(deg, {})
        if a or b:
            colors[deg] = mix(a or b, b or a, t)

    # Voicing: SK has full weights; baseline only has averages, so shift SK numbers toward them.
    sv, gv = sk['voicing'], gb['voicing']
    voicing = {
        'spread': sv['spread'],
        'bass_center': lerp(gv['avg_bass_midi'], 40.0, t),
        'bass_register': sv['bass_register_midi'],
        'top_register': sv['top_register_midi'],
        'bass_gap': lerp(gv['bass_gap'], sv['bass_to_next_gap_semitones'], t),
        'octave_doubled_bass_prob': lerp(0.25, sv['octave_doubled_bass_prob'], t),
        'top_note_motion_pref': sv['top_note_motion_pref'],
        'span_scale': lerp(gv['avg_span_semitones'] / 27.6, 1.0, t),
    }

    gb_rates = normalize({r: c for r, c in gb['arp']['rates']})
    arp = {
        'rate_weights': mix(gb_rates, sk['arp']['rate_weights'], t),
        'octave_span': lerp(gb['arp']['octave_span'], sk['arp']['octave_span'], t),
    }

    sk_mel = sk['melody']
    melody = {
        'strong_beat_chord_tone_prob': lerp(gb['melody']['strong_beat_chord_tone_prob'],
                                            sk_mel['strong_beat_chord_tone_prob'], t),
        'interval_weights': sk_mel['interval_weights'],
        'durations_beats': sk_mel['durations_beats'],
        # baseline leaps by 5ths more, SK repeats / 4ths more
        'fifth_bias': lerp(1.6, 1.0, t),
        'repeat_bias': lerp(0.6, 1.0, t),
        'dotted_bias': lerp(0.5, 1.0, t),
    }

    return {
        'style': t,
        'bpm': sk['tempo']['default_bpm'],
        'start_weights': mix(_core_only(gb['progression']['start_weights']),
                             _core_only(sk['progression']['start_weights']), t),
        'transitions': {d: mix(gb_tr[d], sk_tr[d], t) for d in CORE_DEGREES},
        'harmonic_rhythm_beats': sk['progression']['harmonic_rhythm_beats'],
        'chord_colors': colors,
        'voicing': voicing,
        'arp': arp,
        'melody': melody,
    }

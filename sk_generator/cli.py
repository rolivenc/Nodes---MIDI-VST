"""Soundkiller MIDI Generator — v0.2 (chords only).

Examples
  py cli.py --random --count 20
  py cli.py --key F --section breakdown --bars 8 --count 20
  py cli.py --key Eb --mood dark --phrygian --spread 0.9 --lock 1=i:m9,5=VI:maj7
  py cli.py --form anchored --style 0.8

Every run writes into out/<timestamp>/ : one chords .mid per idea + summary.txt.
Arp / melody / bass are parked for the plugin stage (arp = Cthulhu-style pattern bank that plays
the chord notes), so this script only writes chords.
"""
import argparse
import copy
import os
import random
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from engine import blend, progression, voicing                          # noqa: E402
from engine.theory import parse_key, chord_name, NOTE_NAMES, midi_to_name, CORE_DEGREES  # noqa: E402
import export                                                          # noqa: E402

VERSION = '0.2'
FAVORITE_TONICS = ['F', 'Eb', 'C', 'Bb', 'E', 'D', 'G', 'Ab']
FAV_WEIGHTS = [0.2, 0.17, 0.16, 0.14, 0.1, 0.09, 0.08, 0.06]


def parse_mood(s):
    named = {'dark': 0.15, 'moody': 0.35, 'neutral': 0.5, 'emotional': 0.6, 'euphoric': 0.85}
    return named[s] if s in named else float(s)


def parse_locks(s):
    """'1=VI,3=iv:m9' -> {0: ('VI', None), 2: ('iv', 'm9')} (bars are 1-based on the CLI)."""
    out = {}
    if not s:
        return out
    for part in s.split(','):
        bar, spec = part.split('=')
        deg, _, q = spec.partition(':')
        if deg not in CORE_DEGREES:
            raise SystemExit(f'lock degree must be one of {CORE_DEGREES}, got {deg}')
        out[int(bar) - 1] = (deg, q or None)
    return out


def generate_idea(a, style, seed, tonic_pc):
    rng = random.Random(seed)
    prof = blend.build_profile(style)
    chords, info = progression.generate(
        rng, prof, bars=a.bars, section=a.section, mood=a.mood, tension=a.tension,
        complexity=a.complexity, phrygian=a.phrygian, locks_by_bar=a.locks, form=a.form)
    tex = voicing.voice_progression(rng, prof, chords, tonic_pc, a.spread)
    info.update(notes=len(chords[0].voicing), doubled_bass=tex['double'])
    return chords, info


def describe(chords, tonic_pc):
    names, romans = [], []
    for c in chords:
        lock = '*' if c.locked else ''
        names.append(f'{chord_name(c.degree, c.quality, tonic_pc)}{lock}')
        romans.append(f'{c.degree}{"" if c.quality in ("m", "maj") else c.quality}')
    return ' – '.join(names), ' – '.join(romans)


def main(argv=None):
    ap = argparse.ArgumentParser(description=f'Soundkiller MIDI Generator v{VERSION} (chords)')
    ap.add_argument('--key', help='minor tonic, e.g. F, Eb, C#. Default: random favourite key')
    ap.add_argument('--section', default='intro', choices=['intro', 'breakdown', 'build', 'drop'])
    ap.add_argument('--form', choices=['loop', 'anchored'], default=None,
                    help='loop = 2-4 chord cell repeated; anchored = keeps returning to a home chord. Default: random')
    ap.add_argument('--mood', default='moody', type=parse_mood,
                    help='0 (dark) .. 1 (euphoric), or dark|moody|neutral|emotional|euphoric')
    ap.add_argument('--phrygian', action='store_true', help='boost bII (Spanish colour)')
    ap.add_argument('--spread', type=float, default=0.3, help='0 tight .. 1 deadmau5-wide')
    ap.add_argument('--style', type=float, default=1.0, help='0 genre baseline .. 1 Soundkiller')
    ap.add_argument('--complexity', type=float, default=0.6, help='0 triads .. 1 extended chords')
    ap.add_argument('--tension', type=float, default=0.4, help='0 restful .. 1 tense')
    ap.add_argument('--bars', type=int, default=8)
    ap.add_argument('--count', type=int, default=20)
    ap.add_argument('--seed', type=int, default=None)
    ap.add_argument('--bpm', type=float, default=150)
    ap.add_argument('--lock', dest='locks', type=parse_locks, default={},
                    help='lock chords by bar: 1=i:m9,5=VI  (degree[:quality], 1-based bars)')
    ap.add_argument('--ab', action='store_true', help='also render each idea in genre-baseline style')
    ap.add_argument('--random', action='store_true',
                    help='randomize section, form, mood, spread, style, complexity, tension, phrygian, bars per idea')
    ap.add_argument('--out', default=os.path.join(HERE, 'out'))
    args = ap.parse_args(argv)

    base_seed = args.seed if args.seed is not None else random.randrange(1_000_000)
    label = 'random' if args.random else args.section
    run_dir = os.path.join(args.out, time.strftime('%Y%m%d-%H%M%S') + f'_{label}_s{base_seed}')
    os.makedirs(run_dir, exist_ok=True)

    styles = [('SK', args.style)] + ([('GENRE', 0.0)] if args.ab else [])
    key_rng = random.Random(base_seed)
    lines = [f'Soundkiller MIDI Generator v{VERSION} — chords',
             f'section={args.section} form={args.form or "random"} mood={args.mood} phrygian={args.phrygian} '
             f'spread={args.spread} style={args.style} complexity={args.complexity} tension={args.tension} '
             f'bars={args.bars} bpm={args.bpm} seed={base_seed} locks={args.locks or "-"}'
             + ('\nRANDOM MODE: settings picked per idea (see each entry)' if args.random else ''), '']

    for i in range(args.count):
        seed = base_seed + i
        key = args.key or key_rng.choices(FAVORITE_TONICS, FAV_WEIGHTS)[0]
        tonic_pc = parse_key(key)
        kname = NOTE_NAMES[tonic_pc] + 'm'
        a, idea_styles = args, styles
        if args.random:
            r = random.Random(seed * 7919 + 1)
            a = copy.copy(args)
            a.section = r.choice(['intro', 'breakdown', 'build', 'drop'])
            a.form = args.form or r.choice(['loop', 'anchored'])
            a.mood = round(r.uniform(0.0, 1.0), 2)
            a.spread = round(r.choice([r.uniform(0, 0.4), r.uniform(0.3, 0.7), r.uniform(0.7, 1.0)]), 2)
            a.complexity = round(r.uniform(0.3, 1.0), 2)
            a.tension = round(r.uniform(0.1, 0.9), 2)
            a.phrygian = r.random() < 0.2
            a.bars = r.choice([4, 8, 8, 16])
            if not args.ab:
                idea_styles = [('SK', round(r.uniform(0.5, 1.0), 2))]
        for tag, style in idea_styles:
            chords, info = generate_idea(a, style, seed, tonic_pc)
            stem = f'{i + 1:02d}_{tag}_{kname}_{a.section}'
            export.write_parts(os.path.join(run_dir, stem + '.mid'), a.bpm,
                               [('Chords', export.chord_notes(chords))], title=stem)
            names, romans = describe(chords, tonic_pc)
            lines.append(f'{stem}  (seed {seed})  form={info["form"]}  '
                         f'{info["rate_beats"] // 4 if info["rate_beats"] >= 4 else info["rate_beats"] / 4} bar/chord'
                         f'  {info["notes"]} notes{" (doubled bass)" if info["doubled_bass"] else ""}')
            if args.random:
                lines.append(f'   bars={a.bars} mood={a.mood} spread={a.spread} style={style} '
                             f'complexity={a.complexity} tension={a.tension} phrygian={a.phrygian}')
            lines.append(f'   {names}')
            lines.append(f'   {romans}')
            lines.append(f'   voicing #1: {" ".join(midi_to_name(p) for p in chords[0].voicing)}')
        lines.append('')

    with open(os.path.join(run_dir, 'summary.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines))
    print('\n'.join(lines))
    print(f'\nWrote {args.count * len(styles)} ideas to {run_dir}')


if __name__ == '__main__':
    main()

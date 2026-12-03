# Soundkiller MIDI Generator — v0.2 (chords only)

Python prototype of the chord engine. Arp / melody / bass are parked for the plugin stage
(the arp will be a Cthulhu-style bank of patterns that play the notes of the generated chords).
`engine/arp.py` and `engine/melody.py` are the v0.1 versions, kept for reference but not used.

## Run (PowerShell)
```powershell
py -m pip install mido
cd "$HOME\Documents\Claude Projects\Nodes - MIDI VST\sk_generator"
py cli.py --random --count 20
explorer out
```
Each run makes `out\<timestamp>_<section or random>_s<seed>\` with one chords `.mid` per idea and `summary.txt`.
Same seed + same settings = same output (fixed in v0.2).

## Settings
| Flag | Options | What it does |
|---|---|---|
| `--section` | intro / breakdown / build / drop | chord rate + degree bias (builds end on VII / V / v) |
| `--form` | loop / anchored | loop = 2–4 chord cell repeated (35% turnaround on the last pass); anchored = keeps returning to a home chord (VI, i or iv) like 07_SK_Fm_breakdown. Default random |
| `--mood` | 0 dark … 1 euphoric, or dark/moody/neutral/emotional/euphoric | dark boosts i/iv/v/bII, bright boosts VI/III/VII |
| `--phrygian` | flag | boosts bII |
| `--spread` | 0 tight … 1 deadmau5-wide | gaps between upper voices; wide = 3–4 notes, big gaps low |
| `--style` | 0 genre … 1 Soundkiller | blends the two profiles |
| `--complexity` | 0 … 1 | plain triads → 7/9/add9 colours |
| `--tension` | 0 … 1 | more v / VII / bII, less tonic |
| `--lock` | `1=i:m9,5=VI:maj7` | fix chords by bar; neighbours re-fit around them |
| `--random` | flag | random section, form, mood, spread, style, complexity, tension, phrygian, bars per idea |
| `--ab` | flag | also render each idea in genre-baseline style |
| `--bars` `--count` `--seed` `--key` `--bpm` | | defaults 8 / 20 / random / random favourite key / 150 |

## v0.2 rules
**Progression**
- Structure first: a loop cell or an anchored walk, not a free random walk.
- One chord rate per progression (intro/breakdown: 1 or 2 bars per chord; build/drop: 1 bar or 2 beats).
- One colour per chord for the whole progression (VI stays maj7 every time it comes back).
- Never the same root twice in a row.
- Pad qualities only: m, m7, m9, madd9, maj, maj7, maj9, add9, 6, m6 (+ 7sus4 on VII / v). No power chords, plain sus, vii, I, III7.
- Your signature moves get a boost: i↔VI, VI→iv, iv→i, i→III, III→VI, v→VI, VI→VII→i, VI→bII→iv.

**Voicing**
- One texture per progression (note count, doubled bass, spread).
- Bass = root between C2 and D3, moving to the nearest octave.
- Upper voices move to the nearest chord tones (real voice leading); the third and colour tones are kept.
- Loops repeat with identical voicings.
- Measured over 400 random progressions: top note holds or moves a step ~87% of the time, ~1.5 shared notes per change, avg span ~33 st (yours: ~28).

## Next
- Re-run `analyze.py` exporting full transition counts and your actual 4-chord loops, then weight loop cells from those.
- Plugin stage: Cthulhu-style arp bank on the chord notes, drag-out, MIDI out.

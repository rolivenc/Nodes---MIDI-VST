# Soundkiller MIDI Generator — Project Handoff

*Compiled 2026-12-01. Paste or attach this file at the start of a new chat to pick up where we left off. Reference files that belong next to it:*

- `soundkiller_melodic_dubstep_profile.json`: my style profile (learned from 107 of my own MIDI files)
- `genre_baseline_profile.json`: genre baseline (learned from 250 sample-pack MIDI files)
- `parse.py` and `analyze.py`: the analysis scripts that produced both profiles (optional, for re-running)

---

## 1. Who I am (context for the assistant)

- Rafael Olivencia, producer and YouTube creator as **Soundkiller** (bass design, sound shaping, FL Studio tutorials).
- **DAW:** FL Studio (primary). Windows PC; Mac/Xcode available for builds.
- **Plugin dev experience:** JUCE VST3 (PARTIKL colorizer, Combfield port), Korg logue SDK effects. Comfortable with C++ and Python.
- **Musical background:** about 10 years of trumpet (La Libre de Música, then the UPRM band) at an advanced level in **stage band, concert band and symphonic band**. My favorite piece was *Fuego del Alma* (Carl Strommen; pasodoble/flamenco, Spanish/phrygian harmony).
- **Influences that show in my writing:** Au5, Virtual Riot (melodic side), Mitis, Seven Lions (arps), Illenium (scale and emotion), **deadmau5 (very wide, spaced-out chords)**.

---

## 2. The plugin concept

A **generative MIDI plugin (VST3)** that writes chords, progressions, arps and melodies. The first target genre is **melodic dubstep**, focused on **intros, breakdowns, builds and melodic drop hooks** (not riddim/bass).

**Requirements**
- Smart and context-aware: regenerates around **locked** chords or bars; melody follows the chords.
- Beginner-friendly: no theory needed on the main screen (mood/macro knobs instead of Roman numerals).
- Modes: **Progression, Chords, Arp, Melody** (Bass is minimal: roots only for now).
- **Drag-and-drop MIDI** out of the plugin into the DAW.
- **MIDI out** to other plugins, like Cthulhu (in FL: set the wrapper's output port to match the target synth's input port).
- **Design:** slick and minimal, nothing flashy. The generative engine is the focus.

**Planned controls**
- **Section:** Intro / Breakdown / Build / Drop. Steers density, register and tension.
- **Mood:** dark ↔ euphoric, plus a **Phrygian/Spanish** option (boosts bII).
- **Spread:** tight cluster → deadmau5-wide. Wider means fewer notes (down to 3–4), large gaps low, color tones up high.
- **Style:** morphs between **genre baseline** and **Soundkiller** profiles (blend the two JSONs).
- **Complexity / Tension**
- **Lock + dice + history/undo**, and lock rhythm while regenerating pitches.
- Optional **velocity humanize** (off by default; 76% of my files use flat velocity).
- Future ideas: a **"Section" voicing mode** (brass/big band close voicing with moving inner lines) and **breath-aware phrasing** in Melody mode (2- or 4-bar phrases with space).

---

## 3. Analysis results — my writing (107 self-made files)

Source folder: `Desktop\MIDI CHORDS` (117 files). Excluded: Moonlight Sonata ×3, Pirates of the Caribbean medley, Cymatics Lovecraft, FL default1–3, an empty hi-hat file, an empty arp file, and `untitled.mid` (full arrangement). Breakdown: 71 chord files, 32 arps, 4 mixed.

**Key and tempo**
- About 79% minor. Favorite tonics: **F, Eb, C, Bb**, then E, D, G, Ab minor (flat-side "band keys").
- **150 BPM** is the default (57 files), with 140 second.

**Progressions (minor-key frame)**
- Chord frequency: i 26% · VI 23% · III 13% · iv 13% · v 8% · VII 7.5% · bII 2% · major V only about 1%.
- Opening chord: i (44%), VI (24%), iv (11%).
- Top moves: VI→i, i→VI, VI→iv, i→III, iv→i, i→v, III→VI, v→VI, iv→VI.
- Modal, not functional: **minor v (usually v7) beats major V about 7:1**. VI–VII–i is used sparingly.
- Phrygian **bII** shows up 3× more than in the packs (e.g. Chords_19: C#maj7 → Cm7; Chord_Progression_03: Fm9 – C#maj9 – Abadd9 – F#maj9).
- About 15% of files are two-chord vamps (iv9↔IIImaj9, i↔VI, Ebm↔C#).
- Harmonic rhythm: mostly 1 chord per bar, with 2-beat and 1-beat changes too.

**Chord color by degree**
- i: m (35%), m9 (19%), madd9 (15%), m7, 5
- iv: **m9 (41%)**, m, madd9, m7
- v: **m7 (46%)**, m, 5
- VI: **maj7 (30%), add9 (21%), maj9 (19%)**, plain triad only 15%
- III: maj9 (27%), add9 (23%), maj, maj7
- VII: plain maj (40%), add9, 5, 7sus4
- bII: maj9 (47%), sus2, maj7

**Voicing**
- 4–5 notes on average (4.7). Span about 2.3 octaves (27.6 semitones).
- Bass around E2 (MIDI ~40), alone, with about an **octave gap** to the upper cluster. The bass is octave-doubled 50% of the time.
- The top note moves by a whole step or holds most of the time (hidden melody on top). About 1.7 notes carry over between chords.
- **Spacing trend (deadmau5 influence):** from about Aug 2024 on, many chords use **3–4 notes with 10–17-semitone gaps**, spanning 2.5–4+ octaves. Examples: Chords_04_Cmin, Chords_05_Cmin, Chords_04, Chords_15, and **Chords_12 (4 notes over 52 semitones)**. Tight voicings are still in use too (Chords_07, chords_02, Chords_19), so spacing is a deliberate choice.

**Arps**
- **1/16** in 25 of 32 files. About 2.2 octaves wide. Zigzag up/down contours; straight-down runs are rare.
- 17 arp files share the exact same rhythm (one template, notes swapped).
- 3-against-4 grouping, e.g. Arp_11_Trancy accents every three 16ths.

**Melody** (thin data, mostly from multi-track files)
- 83% of strong-beat notes are chord tones.
- Lots of repeated notes, whole steps, **4ths** and 5ths (trumpet/fanfare shapes).
- Durations: 8ths, **dotted 8ths (signature)** and 16ths.

**Workflow habits**
- Iterates: same rhythm with new notes, the same progression in two keys (Chords_17/18 are a half step apart; Chords_20/21).
- Evolution: 2016–19 mostly triads (~40% extended chords) → 2020+ ~85% extended → 2025–26 ~64% (more rhythm and texture focus).

---

## 4. Genre baseline (250 sample-pack files) vs. me

Source folder: `Desktop\MIDI non SK`. Included: Cymatics Essential MIDI (50), WCA (10), Lev3/Lev4 chords, piano loops, arps, leads, plucks, and 50 music loops (all the 150 BPM ones plus a spread of others). Bassline loops were skipped.

| | Me | Packs |
|---|---|---|
| VII usage | 7.5% | 13.2% (VI→VII is their go-to) |
| iv + v usage | 21% | 16% |
| bII | 2.1% | 0.7% |
| Plain triads | 30% | 41% |
| m9 | 10.2% | 4.9% |
| VI as a plain triad | 15% | 36% |
| Notes per chord | 4.7 | 4.25 |
| Span | ~27.6 st | ~22.9 st |
| Average bass | E2 (~40) | A#2 (~46) |
| Arp rate | 1/16 dominant | 1/8 dominant |
| Arp range | 2.2 octaves | 1.4 octaves |
| Lead strong-beat chord tones | 83% | 95% |
| Lead intervals | repeats, 4ths | 5th leaps |
| Rhythm feel | dotted 8ths | more triplets |

Shared by both (normal good practice, not my signature): stepwise top-note motion and about the same number of shared notes between chords.

---

## 5. JSON profile format (what the engine loads)

`soundkiller_melodic_dubstep_profile.json` keys:
- `tempo`, `key.mode_weights`, `key.favorite_tonics`
- `progression.start_weights`: degree → probability
- `progression.transitions`: degree → {next degree → probability}. Degrees: i, bII, III, iv, v, VI, VII, vii, V, I
- `progression.harmonic_rhythm_beats`, `length_bars`, `signature_moves`
- `chord_colors`: degree → {quality → probability}. Qualities: m, maj, 5, m7, m9, madd9, maj7, maj9, add9, sus2, sus4, 7sus4, 7, 6, m6, aug, dim, m7b5
- `voicing`: note-count weights, span range, bass/top registers, bass gap, octave-doubled bass probability, top-note motion preferences
- `arp`: rate weights, octave span, contour
- `melody`: strong-beat chord-tone probability, interval weights, duration weights, onset grid
- `humanize`

`genre_baseline_profile.json` has the same progression and chord_colors structure, plus summary voicing, arp and melody stats.

Degree → semitone offset from the minor tonic: i 0, bII 1, III 3, iv 5, v/V 7, VI 8, VII/vii 10, I 0.

**Known issues to fix first**
1. The transitions were built from the **top-40 transition list only**, plus smoothing, so the rows for V and I are uniform (no data). Rebuild from full transition counts (re-run `analyze.py` with all counts exported).
2. The Spread findings (section 3) aren't in the JSON yet. Add a `voicing.spread` block: wide mode = 3–4 notes, 10–17-semitone gaps, span up to ~52.
3. About 5% of chord labels may be wrong (e.g. Chords_05_Cmin reads as C# minor; Chord_Progression_06_Fmin was framed in the wrong key).
4. Melody stats are weak. Plan: export 10–15 lead MIDIs from finished tracks (paired with their chords) and re-analyze.

---

## 6. Build plan

**Step 1: Python prototype (starting here).** The goal is to hear the rules quickly in FL Studio.
- Library: `mido` (pip install mido), pure Python, writes `.mid` files.
- Suggested structure:
  ```
  sk_generator/
    profiles/      soundkiller_melodic_dubstep_profile.json, genre_baseline_profile.json
    engine/
      theory.py    # degrees→pitches, chord-quality interval sets, scales
      progression.py  # weighted next-chord choice, lock support, section rules
      voicing.py   # bass + gap + cluster, voice leading (min top-note motion), Spread
      arp.py       # rate, contour, octave span, 3-against-4 option, follows chords
      melody.py    # chord-tone on strong beats, interval/duration weights, dotted rhythms, motif repeat
      blend.py     # Style knob: interpolate two profiles
    export.py      # write .mid (chords, arp, melody as separate files/tracks), 150 BPM default
    cli.py         # e.g. --key F --mood dark --section intro --spread 0.7 --style 1.0 --bars 8 --count 20 --seed 42
    out/
  ```
- First milestone: generate about 20 intro progressions plus a matching arp in **Soundkiller style vs. genre style** so I can A/B them in FL.
- Rules to include from day one:
  - Prefer minor v over major V; keep VII–i and major V for Build/pre-drop sections.
  - Decorate VI (maj7/add9/maj9) and iv (m9); keep i simpler.
  - Allow bII, boosted by the Phrygian mood.
  - Voicing: bass alone, then roughly an octave gap, then a cluster. Minimize top-note motion.
  - Spread: thin to 3–4 notes as it widens; keep big gaps low and color tones high.
  - Arp: 1/16 default, about 2 octaves, zigzag contour.
  - Lock: fixed chords stay put and the neighboring chords are regenerated to fit them.
- Iterate by ear, then lock in the rules.

**Step 2: port the engine to C++.** Plain code with no JUCE dependencies, plus a command-line test tool.

**Step 3: JUCE plugin shell.** Instrument with `producesMidi = true`, host transport sync, MIDI out, drag-out via a temp `.mid` file and `performExternalDragDropOfFiles`, plus state save/load.

**Step 4: minimal UI.** Piano-roll strip, clickable chord blocks for locking, dice button, and the Section, Mood, Spread, Style and Complexity knobs.

**Later:** more genres (each one is mostly a new profile JSON), a Bass mode for growls/wobbles, other producer profiles, and a "Section" brass voicing mode.

---

## 7. Analysis pipeline (for re-running or adding data)

- `parse.py <midi_folder> <out.json>`: dumps all notes (pitch, start/duration in beats, velocity, track) and drops the drum channel.
- `analyze.py <notes.json> <analysis.json>`:
  - Key detection uses Krumhansl-Kessler profiles; a key in the filename (e.g. `_Fmin`, `D# Min`, `_Am_`) overrides it.
  - Chord segmentation is sustained-onset based, with 2-beat windows as a fallback for rhythmic files.
  - Chords are named by template matching. Stats use a minor-key frame (major files are mapped to their relative minor), and neutral chords (5, sus) get diatonic case.
  - Outputs degree frequency, transitions, chord colors per degree, voicing, arp, melody and velocity stats.
- Run with `python -I` (isolated mode).

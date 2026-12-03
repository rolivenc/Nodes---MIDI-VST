# Nodes chord engine (C++) — Phase 2

A C++17 port of the `sk_generator` v0.2 Python chord engine. It has no dependencies: plain standard
library, no JUCE. The Phase 3 JUCE plugin links `nodes_engine` as a static library, and `nodes_cli`
is the command-line test tool for A/B-ing against the Python version in FL Studio.

## Build

**Mac** (Terminal; Xcode command-line tools + CMake). The result is a universal arm64 + x86_64 binary.
```bash
cd "/Volumes/Cache Storage Drive/Documents/Claude/Nodes - MIDI VST/nodes_engine"
cmake -S . -B build-mac
cmake --build build-mac --config Release
./build-mac/nodes_cli --random --count 20
```

**Windows** (PowerShell; Visual Studio 2022 with the C++ workload + CMake)
```powershell
cd "\\DESKTOP-H6AAARM\Cache Storage Drive\Documents\Claude\Nodes - MIDI VST\nodes_engine"
cmake -S . -B build-win
cmake --build build-win --config Release
.\build-win\Release\nodes_cli.exe --random --count 20
explorer out
```
Use a separate build folder per OS (`build-mac` / `build-win`) so the two machines don't overwrite each
other's CMake cache on the share. The profile JSONs are copied next to the executable after each build.

## CLI

It takes the same flags as `cli.py`, plus two new ones:

| Flag | What it does |
|---|---|
| `--notes N` | **Note-count knob** (2–8, 0 = auto). Thins or fills every chord without regenerating it. The bass and top note always stay; doubled bass, doubled notes, 5ths and upper roots go first; the 3rd and colour tones stay longest. Use `--notes 4` for the Matriarch / minilogue. |
| `--stats N` | Prints voice-leading and chord stats over N random progressions (writes no files). |

Everything else works as in v0.2: `--key --section --form --mood --phrygian --spread --style --complexity
--tension --lock --bars --count --seed --bpm --ab --random --out --profiles`.
Each run writes `out/<timestamp>_<label>_s<seed>/` with one chords `.mid` per idea plus `summary.txt`.

## Port check (400 random progressions each)

| | Python v0.2 | C++ |
|---|---|---|
| Top note holds or moves ≤ 2 st | 86–88% | 86–90% |
| Shared notes per change | 1.29–1.34 | 1.33 |
| Avg span | 33.4–33.7 st | 34.4 st |
| Avg notes per chord | 4.2–4.3 | 4.3 |
| i / VI / III / iv / VII / v / bII | 26 / 27 / 14 / 14 / 8.5 / 5.4 / 5.3 % | 25 / 27 / 14 / 15 / 8.8 / 6.6 / 4.1 % |

The rules are identical. The **random number generator is different**, though: the C++ engine uses its own
deterministic generator (xoshiro256**), which gives the same results on Mac, Windows and any compiler.
So the same seed gives the same output across C++ builds, but **not** the same output as the Python script.

## API (what the plugin will call)

```cpp
#include "nodes/Generator.h"

nodes::ProfileSet profiles;
profiles.load(skJsonText, genreJsonText);        // in the plugin: from JUCE BinaryData

nodes::GenerateParams p;
p.tonicPc = 5;                                   // F minor
p.section = nodes::Section::Breakdown;
p.spread = 0.8; p.style = 1.0; p.seed = 42;
p.locks.push_back({0, nodes::Degree::i, nodes::Quality::m9});

nodes::Progression prog = nodes::generate(profiles, p);
for (auto& c : prog.chords) {
    auto notes = nodes::withNoteCount(c, 4, prog.tonicPc);   // knob, non-destructive
    // c.startBeats, c.lengthBeats, c.degree, c.quality, c.locked ...
}
```

## Files
```
include/nodes/  Generator.h (public API), Theory.h, Profile.h, Rng.h, Json.h, MidiFile.h
src/            Progression.cpp (progression.py), Voicing.cpp (voicing.py), Profile.cpp (blend.py),
                Generator.cpp (generate + note-count knob), Theory.cpp, Json.cpp, MidiFile.cpp
tools/          nodes_cli.cpp (cli.py)
profiles/       the two profile JSONs (copies of sk_generator/profiles)
```

## Changes from the Python version
- Locks with `V`, `I` or `vii` next to an unlocked chord crashed `progression.py` (KeyError in
  `_Ctx.T`). The C++ version handles them.
- Each voice carries a role (bass, 3rd, 5th, colour…), which the note-count knob uses.

## Next: Phase 3 (JUCE plugin shell)
Instrument with `producesMidi = true`, host transport sync, MIDI out (for Cthulhu-style chaining),
drag-out through a temp `.mid` file, state save/load, and the Note count + Spacing knobs. The
key/scale/chord detection from incoming notes and the Cthulhu-style arp bank also belong in the plugin.

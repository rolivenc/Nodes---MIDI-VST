#pragma once
// Nodes chord engine — public API (C++17, no dependencies).
//
//   nodes::ProfileSet profiles;  profiles.load(skJson, genreJson);
//   nodes::GenerateParams p;     p.tonicPc = 5; p.section = nodes::Section::Intro; p.seed = 42;
//   nodes::Progression prog = nodes::generate(profiles, p);
//   auto notes = nodes::withNoteCount(prog.chords[0], 4);   // note-count knob, non-destructive
#include "nodes/Profile.h"
#include "nodes/Rng.h"
#include "nodes/Theory.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace nodes {

enum class Section { Intro, Breakdown, Build, Drop };
enum class Form { Random, Loop, Anchored };

const char* sectionName(Section s);
bool sectionFromName(const std::string& s, Section& out);
const char* formName(Form f);

struct ChordLock {
    int bar = 0;                         // 0-based
    Degree degree = Degree::i;
    std::optional<Quality> quality;      // empty = engine picks the colour
};

struct GenerateParams {
    int tonicPc = 5;                     // minor tonic pitch class (F = 5)
    int bars = 8;
    Section section = Section::Intro;
    Form form = Form::Random;
    double mood = 0.35;                  // 0 dark .. 1 euphoric
    bool phrygian = false;
    double spread = 0.3;                 // 0 tight .. 1 deadmau5-wide
    double style = 1.0;                  // 0 genre baseline .. 1 Soundkiller
    double complexity = 0.6;             // 0 triads .. 1 extended
    double tension = 0.4;                // 0 restful .. 1 tense
    std::vector<ChordLock> locks;
    uint64_t seed = 0;
};

/// Role of a voice inside the chord, used by the note-count knob to decide what to drop first.
enum class Role { Bass, BassDouble, Root, Third, Fifth, Sus, Color };

struct Voice {
    int pitch = 0;
    Role role = Role::Root;
};

struct Chord {
    Degree degree = Degree::i;
    Quality quality = Quality::m;
    double startBeats = 0;
    double lengthBeats = 4;
    bool locked = false;
    std::vector<Voice> voicing;          // ascending pitch
    std::vector<int> pitches() const;
};

struct Progression {
    std::vector<Chord> chords;
    Form form = Form::Loop;
    int rateBeats = 4;
    int notesPerChord = 0;
    bool doubledBass = false;
    int tonicPc = 0;
    double totalBeats() const;
};

Progression generate(const ProfileSet& profiles, const GenerateParams& params);

/// Note-count knob: thin a chord down (or fill it up, max 8) without regenerating.
/// Keeps the bass and the top note (the hidden melody) fixed; drops doubled/structural notes
/// first and keeps the third and colour tones longest. targetCount <= 0 returns it unchanged.
std::vector<int> withNoteCount(const Chord& chord, int targetCount, int tonicPc);

} // namespace nodes

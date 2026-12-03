#pragma once
#include "nodes/Generator.h"

namespace nodes::detail {

/// Degrees + colours + timing (port of progression.py v0.2).
void buildProgression(Rng& rng, const EngineProfile& prof, const GenerateParams& params, Progression& out);

/// Voicing + voice leading (port of voicing.py v0.2). Fills Chord::voicing.
void voiceProgression(Rng& rng, const EngineProfile& prof, Progression& prog, double spread);

/// Role of an interval (mod 12) inside a chord quality.
Role roleOfInterval(int semis);

} // namespace nodes::detail

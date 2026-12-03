#pragma once
// Style profiles: load the two JSONs once, then blend them per generation (Style knob).
#include "nodes/Json.h"
#include "nodes/Theory.h"
#include <array>
#include <string>

namespace nodes {

/// Weights indexed by note count 0..8.
using CountWeights = std::array<double, 9>;

/// Normalised view of the profile the generator reads. style 0 = genre baseline, 1 = Soundkiller.
struct EngineProfile {
    double style = 1.0;
    double bpm = 150;
    DegreeWeights start{};
    std::array<DegreeWeights, kNumDegrees> transitions{};
    std::array<QualityWeights, kNumDegrees> colors{};
    std::array<bool, kNumDegrees> hasColors{};

    struct Voicing {
        CountWeights tightNotes{};
        CountWeights wideNotes{};
        double wideMaxSpan = 52;
        double bassCenter = 40;
        double octaveDoubledBassProb = 0.5;
        std::array<double, 5> topMotionPref{};   // |top move| 0,1,2,3,4+ semitones
        double spanScale = 1.0;
    } voicing;
};

class ProfileSet {
public:
    /// Load from JSON text (e.g. from files, or JUCE BinaryData in the plugin). Throws on bad JSON.
    void load(const std::string& soundkillerJson, const std::string& genreJson);
    /// Convenience: read both files from a folder. Returns false + message on failure.
    bool loadFromFolder(const std::string& folder, std::string& error);

    bool isLoaded() const { return loaded; }
    EngineProfile blend(double style) const;

private:
    JsonValue sk, gb;
    bool loaded = false;
};

} // namespace nodes

#pragma once
// Music theory basics: degrees (minor-key frame), chord qualities, names.
#include <array>
#include <string>
#include <vector>

namespace nodes {

enum class Degree : int { i, bII, III, iv, v, V, VI, VII, vii, I };
constexpr int kNumDegrees = 10;
constexpr std::array<Degree, kNumDegrees> kAllDegrees{
    Degree::i, Degree::bII, Degree::III, Degree::iv, Degree::v,
    Degree::V, Degree::VI, Degree::VII, Degree::vii, Degree::I};

enum class Quality : int {
    maj, m, dim, aug, five, sus2, sus4, sus7_4, dom7, maj7, m7, m7b5,
    add9, madd9, maj9, m9, six, m6
};
constexpr int kNumQualities = 18;

using DegreeWeights = std::array<double, kNumDegrees>;
using QualityWeights = std::array<double, kNumQualities>;

inline int idx(Degree d) { return int(d); }
inline int idx(Quality q) { return int(q); }

const char* degreeName(Degree d);
bool degreeFromName(const std::string& s, Degree& out);
int degreeOffset(Degree d);                 // semitones above the minor tonic
bool isLowerDegree(Degree d);               // i, iv, v, vii

const char* qualityName(Quality q);         // profile vocabulary: "maj", "m", "5", "7sus4", ...
bool qualityFromName(const std::string& s, Quality& out);
const std::vector<int>& qualityIntervals(Quality q);
bool isExtended(Quality q);
bool qualityFitsDegree(Degree d, Quality q);

extern const char* const kNoteNames[12];
int parseKey(const std::string& name);      // "F", "Eb", "C#m", "F min" -> pitch class, -1 on error
int degreeRootPc(Degree d, int tonicPc);
std::string chordName(Degree d, Quality q, int tonicPc);   // "Fm9", "Db", "Abmaj7"
std::string romanName(Degree d, Quality q);                // "ivm9", "VI", "VIImaj7"
std::string midiToName(int p);                             // 60 -> "C4"

} // namespace nodes

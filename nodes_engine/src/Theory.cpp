#include "nodes/Theory.h"
#include <algorithm>
#include <cctype>

namespace nodes {

const char* const kNoteNames[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

static const char* const kDegreeNames[kNumDegrees] = {"i", "bII", "III", "iv", "v", "V", "VI", "VII", "vii", "I"};
static const int kDegreeOffsets[kNumDegrees] = {0, 1, 3, 5, 7, 7, 8, 10, 10, 0};

static const char* const kQualityNames[kNumQualities] = {
    "maj", "m", "dim", "aug", "5", "sus2", "sus4", "7sus4", "7", "maj7", "m7", "m7b5",
    "add9", "madd9", "maj9", "m9", "6", "m6"};

static const std::vector<int> kIntervals[kNumQualities] = {
    {0, 4, 7}, {0, 3, 7}, {0, 3, 6}, {0, 4, 8}, {0, 7},
    {0, 2, 7}, {0, 5, 7}, {0, 5, 7, 10},
    {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 3, 6, 10},
    {0, 4, 7, 14}, {0, 3, 7, 14}, {0, 4, 7, 11, 14}, {0, 3, 7, 10, 14},
    {0, 4, 7, 9}, {0, 3, 7, 9}};

const char* degreeName(Degree d) { return kDegreeNames[idx(d)]; }
int degreeOffset(Degree d) { return kDegreeOffsets[idx(d)]; }

bool degreeFromName(const std::string& s, Degree& out) {
    for (int k = 0; k < kNumDegrees; ++k)
        if (s == kDegreeNames[k]) { out = Degree(k); return true; }
    return false;
}

bool isLowerDegree(Degree d) {
    return d == Degree::i || d == Degree::iv || d == Degree::v || d == Degree::vii;
}

const char* qualityName(Quality q) { return kQualityNames[idx(q)]; }

bool qualityFromName(const std::string& s, Quality& out) {
    for (int k = 0; k < kNumQualities; ++k)
        if (s == kQualityNames[k]) { out = Quality(k); return true; }
    return false;
}

const std::vector<int>& qualityIntervals(Quality q) { return kIntervals[idx(q)]; }

bool isExtended(Quality q) {
    switch (q) {
        case Quality::maj7: case Quality::m7: case Quality::dom7: case Quality::add9:
        case Quality::madd9: case Quality::maj9: case Quality::m9: case Quality::six:
        case Quality::m6: case Quality::sus7_4: case Quality::m7b5: return true;
        default: return false;
    }
}

static bool isMinorish(Quality q) {
    switch (q) {
        case Quality::m: case Quality::m7: case Quality::m9: case Quality::madd9:
        case Quality::m6: case Quality::dim: case Quality::m7b5: return true;
        default: return false;
    }
}
static bool isMajorish(Quality q) {
    switch (q) {
        case Quality::maj: case Quality::maj7: case Quality::maj9: case Quality::add9:
        case Quality::dom7: case Quality::six: case Quality::aug: return true;
        default: return false;
    }
}
static bool isNeutral(Quality q) {
    return q == Quality::five || q == Quality::sus2 || q == Quality::sus4 || q == Quality::sus7_4;
}

bool qualityFitsDegree(Degree d, Quality q) {
    if (isNeutral(q)) return true;
    return isLowerDegree(d) ? isMinorish(q) : isMajorish(q);
}

int parseKey(const std::string& name) {
    std::string s;
    for (char c : name) if (!std::isspace((unsigned char)c)) s += c;
    auto strip = [&](const std::string& suf) {
        if (s.size() > suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0)
            s.erase(s.size() - suf.size());
    };
    strip("min"); strip("Min"); strip("m");
    if (s.empty()) return -1;
    s[0] = char(std::toupper((unsigned char)s[0]));
    for (int k = 0; k < 12; ++k) if (s == kNoteNames[k]) return k;
    std::string u = s;
    for (auto& c : u) c = char(std::toupper((unsigned char)c));
    static const std::pair<const char*, int> aliases[] = {
        {"DB", 1}, {"D#", 3}, {"GB", 6}, {"G#", 8}, {"A#", 10}, {"CB", 11}, {"FB", 4}, {"E#", 5}, {"B#", 0}};
    for (auto& a : aliases) if (u == a.first) return a.second;
    return -1;
}

int degreeRootPc(Degree d, int tonicPc) { return (tonicPc + degreeOffset(d)) % 12; }

std::string chordName(Degree d, Quality q, int tonicPc) {
    std::string root = kNoteNames[degreeRootPc(d, tonicPc)];
    if (q == Quality::maj) return root;
    return root + qualityName(q);
}

std::string romanName(Degree d, Quality q) {
    std::string r = degreeName(d);
    if (q == Quality::maj || q == Quality::m) return r;
    return r + qualityName(q);
}

std::string midiToName(int p) {
    return std::string(kNoteNames[((p % 12) + 12) % 12]) + std::to_string(p / 12 - 1);
}

} // namespace nodes

#include "Internal.h"
#include <algorithm>
#include <cmath>

namespace nodes {

const char* sectionName(Section s) {
    switch (s) {
        case Section::Intro: return "intro";
        case Section::Breakdown: return "breakdown";
        case Section::Build: return "build";
        case Section::Drop: return "drop";
    }
    return "intro";
}

bool sectionFromName(const std::string& s, Section& out) {
    for (Section x : {Section::Intro, Section::Breakdown, Section::Build, Section::Drop})
        if (s == sectionName(x)) { out = x; return true; }
    return false;
}

const char* formName(Form f) {
    switch (f) {
        case Form::Loop: return "loop";
        case Form::Anchored: return "anchored";
        default: return "random";
    }
}

std::vector<int> Chord::pitches() const {
    std::vector<int> p;
    for (auto& v : voicing) p.push_back(v.pitch);
    return p;
}

double Progression::totalBeats() const {
    return chords.empty() ? 0 : chords.back().startBeats + chords.back().lengthBeats;
}

Progression generate(const ProfileSet& profiles, const GenerateParams& params) {
    Rng rng(params.seed);
    EngineProfile prof = profiles.blend(params.style);
    Progression prog;
    prog.tonicPc = ((params.tonicPc % 12) + 12) % 12;
    detail::buildProgression(rng, prof, params, prog);
    detail::voiceProgression(rng, prof, prog, params.spread);
    return prog;
}

// ---------------------------------------------------------------------------------------------
// Note-count knob
// ---------------------------------------------------------------------------------------------
namespace {

int pcOf(int p) { return ((p % 12) + 12) % 12; }

double dropPriority(const std::vector<Voice>& v, size_t k) {
    // higher = removed sooner
    double s = 0;
    switch (v[k].role) {
        case Role::BassDouble: s = 100; break;
        case Role::Fifth:      s = 60; break;
        case Role::Root:       s = 50; break;   // root is already in the bass
        case Role::Color:      s = 30; break;
        case Role::Sus:        s = 20; break;
        case Role::Third:      s = 10; break;
        case Role::Bass:       s = -1000; break;
    }
    int samePc = 0;
    for (size_t j = 1; j < v.size(); ++j)
        if (j != k && pcOf(v[j].pitch) == pcOf(v[k].pitch)) ++samePc;
    if (samePc) s += 80;                      // doubled pitch class
    // prefer thinning crowded spots so the spacing stays even
    int gapLo = k > 0 ? v[k].pitch - v[k - 1].pitch : 24;
    int gapHi = k + 1 < v.size() ? v[k + 1].pitch - v[k].pitch : 24;
    s += std::max(0, 12 - std::min(gapLo, gapHi)) * 0.5;
    return s;
}

} // namespace

std::vector<int> withNoteCount(const Chord& chord, int targetCount, int tonicPc) {
    std::vector<Voice> v = chord.voicing;
    std::sort(v.begin(), v.end(), [](const Voice& a, const Voice& b) { return a.pitch < b.pitch; });
    auto pitchesOf = [](const std::vector<Voice>& vs) {
        std::vector<int> out;
        for (auto& x : vs) out.push_back(x.pitch);
        return out;
    };
    if (targetCount <= 0 || v.size() < 2) return pitchesOf(v);
    targetCount = std::clamp(targetCount, 2, 8);

    // thin: never the bass (index 0) or the top note (last index)
    while (int(v.size()) > targetCount) {
        size_t best = 0;
        double bestS = -1e9;
        for (size_t k = 1; k + 1 < v.size(); ++k) {
            double s = dropPriority(v, k);
            if (s > bestS) { bestS = s; best = k; }
        }
        if (best == 0) break;
        v.erase(v.begin() + long(best));
    }

    // fill: put chord tones into the widest gaps above the bass, missing colours first
    const int rootPc = degreeRootPc(chord.degree, tonicPc);
    const auto& ivs = qualityIntervals(chord.quality);
    while (int(v.size()) < targetCount) {
        const int bass = v.front().pitch;
        int bestPitch = -1;
        double bestS = -1e9;
        Role bestRole = Role::Root;
        for (size_t k = 0; k + 1 < v.size(); ++k) {
            const int lo = v[k].pitch, hi = v[k + 1].pitch;
            if (hi - lo < 6) continue;
            const double mid = 0.5 * (lo + hi);
            for (int iv : ivs) {
                const int pc = pcOf(rootPc + iv);
                const Role role = detail::roleOfInterval(iv);
                bool present = false;
                for (auto& x : v) if (pcOf(x.pitch) == pc) present = true;
                for (int p = lo + 3; p <= hi - 3; ++p) {
                    if (pcOf(p) != pc || p < bass + 7) continue;
                    if (p < 48 && (p - lo < 5 || hi - p < 5)) continue;   // keep the low end clean
                    double s = (hi - lo) - std::abs(p - mid) * 0.5;
                    if (!present) s += 6;
                    if (role == Role::Color) s += 3;
                    else if (role == Role::Third) s += 2;
                    else if (role == Role::Fifth) s += 1;
                    if (s > bestS) { bestS = s; bestPitch = p; bestRole = role; }
                }
            }
        }
        if (bestPitch < 0) break;
        v.push_back({bestPitch, bestRole});
        std::sort(v.begin(), v.end(), [](const Voice& a, const Voice& b) { return a.pitch < b.pitch; });
    }

    return pitchesOf(v);
}

} // namespace nodes

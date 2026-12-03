#include "nodes/Profile.h"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace nodes {

namespace {

template <size_t N>
void normalize(std::array<double, N>& w) {
    double t = 0;
    for (auto& v : w) { v = std::max(0.0, v); t += v; }
    if (t > 0) for (auto& v : w) v /= t;
}

template <size_t N>
std::array<double, N> mix(const std::array<double, N>& a, const std::array<double, N>& b, double t) {
    std::array<double, N> out{};
    for (size_t k = 0; k < N; ++k) out[k] = (1 - t) * a[k] + t * b[k];
    normalize(out);
    return out;
}

double lerp(double a, double b, double t) { return a + (b - a) * t; }

DegreeWeights readDegreeWeights(const JsonValue& obj) {
    DegreeWeights w{};
    for (auto& kv : obj.object) {
        Degree d;
        if (degreeFromName(kv.first, d)) w[size_t(idx(d))] = kv.second.num();
    }
    return w;
}

bool readQualityWeights(const JsonValue& obj, QualityWeights& w) {
    w = {};
    bool any = false;
    for (auto& kv : obj.object) {
        Quality q;
        if (qualityFromName(kv.first, q)) { w[size_t(idx(q))] = kv.second.num(); any = true; }
    }
    return any;
}

CountWeights readCountWeights(const JsonValue& obj) {
    CountWeights w{};
    for (auto& kv : obj.object) {
        int n = std::atoi(kv.first.c_str());
        if (n >= 0 && n < int(w.size())) w[size_t(n)] = kv.second.num();
    }
    return w;
}

// Known issue #1 in the handoff: V and I rows are uniform (no data). Fallback rows until
// analyze.py is re-run with full counts.
bool fallbackRow(Degree d, DegreeWeights& w) {
    w = {};
    auto set = [&](Degree x, double v) { w[size_t(idx(x))] = v; };
    switch (d) {
        case Degree::V:   set(Degree::i, .7); set(Degree::VI, .2); set(Degree::iv, .1); return true;
        case Degree::I:   set(Degree::i, .4); set(Degree::VI, .3); set(Degree::iv, .2); set(Degree::III, .1); return true;
        case Degree::bII: set(Degree::III, .4); set(Degree::iv, .3); set(Degree::i, .3); return true;
        default:          set(Degree::i, 1.0); return true;
    }
}

std::array<DegreeWeights, kNumDegrees> cleanTransitions(const JsonValue& trans) {
    std::array<DegreeWeights, kNumDegrees> out{};
    for (Degree d : kAllDegrees) {
        const JsonValue& row = trans[degreeName(d)];
        bool uniform = false;
        if (row.isObject() && row.object.size() > 2) {
            double lo = 1e9, hi = -1e9;
            for (auto& kv : row.object) { lo = std::min(lo, kv.second.num()); hi = std::max(hi, kv.second.num()); }
            uniform = hi - lo < 1e-6;
        }
        DegreeWeights w;
        if (!row.isObject() || uniform) fallbackRow(d, w);
        else w = readDegreeWeights(row);
        normalize(w);
        out[size_t(idx(d))] = w;
    }
    return out;
}

std::string readFile(const std::string& path, bool& ok) {
    std::ifstream f(path, std::ios::binary);
    ok = bool(f);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

} // namespace

void ProfileSet::load(const std::string& soundkillerJson, const std::string& genreJson) {
    sk = JsonValue::parse(soundkillerJson);
    gb = JsonValue::parse(genreJson);
    loaded = true;
}

bool ProfileSet::loadFromFolder(const std::string& folder, std::string& error) {
    std::string base = folder;
    if (!base.empty() && base.back() != '/' && base.back() != '\\') base += '/';
    bool ok1, ok2;
    std::string a = readFile(base + "soundkiller_melodic_dubstep_profile.json", ok1);
    std::string b = readFile(base + "genre_baseline_profile.json", ok2);
    if (!ok1 || !ok2) { error = "profile JSONs not found in " + folder; return false; }
    try { load(a, b); } catch (const std::exception& e) { error = e.what(); return false; }
    return true;
}

EngineProfile ProfileSet::blend(double style) const {
    EngineProfile p;
    const double t = std::clamp(style, 0.0, 1.0);
    p.style = t;
    p.bpm = sk["tempo"]["default_bpm"].num(150);

    auto skStart = readDegreeWeights(sk["progression"]["start_weights"]);
    auto gbStart = readDegreeWeights(gb["progression"]["start_weights"]);
    normalize(skStart); normalize(gbStart);
    p.start = mix(gbStart, skStart, t);

    auto skTr = cleanTransitions(sk["progression"]["transitions"]);
    auto gbTr = cleanTransitions(gb["progression"]["transitions"]);
    for (int d = 0; d < kNumDegrees; ++d) p.transitions[size_t(d)] = mix(gbTr[size_t(d)], skTr[size_t(d)], t);

    for (Degree d : kAllDegrees) {
        QualityWeights a, b;
        bool ha = readQualityWeights(gb["chord_colors"][degreeName(d)], a);
        bool hb = readQualityWeights(sk["chord_colors"][degreeName(d)], b);
        if (!ha && !hb) continue;
        normalize(a); normalize(b);
        p.colors[size_t(idx(d))] = mix(ha ? a : b, hb ? b : a, t);
        p.hasColors[size_t(idx(d))] = true;
    }

    const JsonValue& sv = sk["voicing"];
    const JsonValue& gv = gb["voicing"];
    p.voicing.tightNotes = readCountWeights(sv["spread"]["tight"]["notes"]);
    p.voicing.wideNotes = readCountWeights(sv["spread"]["wide"]["notes"]);
    p.voicing.wideMaxSpan = sv["spread"]["wide"]["max_span"].num(52);
    p.voicing.bassCenter = lerp(gv["avg_bass_midi"].num(46.22), 40.0, t);
    p.voicing.octaveDoubledBassProb = lerp(0.25, sv["octave_doubled_bass_prob"].num(0.5), t);
    const JsonValue& pref = sv["top_note_motion_pref"];
    const char* keys[5] = {"0", "1", "2", "3", "4+"};
    for (int k = 0; k < 5; ++k) p.voicing.topMotionPref[size_t(k)] = pref[keys[k]].num(0.03);
    p.voicing.spanScale = lerp(gv["avg_span_semitones"].num(22.86) / 27.6, 1.0, t);
    return p;
}

} // namespace nodes

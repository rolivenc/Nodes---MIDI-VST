// Voicing v0.2 (C++ port of engine/voicing.py).
//
//   * Texture (note count, doubled bass, spread) chosen ONCE per progression.
//   * Bass = root, kept between C2 and D3, moving to the nearest octave.
//   * First chord: bass -> ~octave gap -> upper voices (Spread sets the gaps).
//   * Later chords: each upper voice moves to a nearby chord tone, keeping the third/defining tone,
//     colour tones and the top note's motion in Soundkiller style.
//   Spread 0 = tight (upper voices close), 1 = deadmau5-wide (3-4 notes, 10-17 st gaps).
#include "Internal.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <tuple>

namespace nodes::detail {

Role roleOfInterval(int iv) {
    if (iv == 0) return Role::Root;
    int m = iv % 12;
    if (m == 3 || m == 4) return Role::Third;
    if (m == 6 || m == 7 || m == 8) return Role::Fifth;
    if (m == 5) return Role::Sus;
    return Role::Color;   // 9th (2/14), 6th (9), 7ths (10/11)
}

namespace {

constexpr int kBassLo = 36, kBassHi = 50;         // C2 .. D3
constexpr double kTopHiTight = 79, kTopHiWide = 88;
constexpr int kFirstCandidates = 80;

struct RoleTone { int semis; Role role; };

std::vector<RoleTone> roles(Quality q) {
    std::vector<RoleTone> out;
    for (int iv : qualityIntervals(q)) out.push_back({iv % 12, roleOfInterval(iv)});
    return out;
}

struct Texture {
    int nUpper = 3;
    bool doubled = false;
    double maxSpan = 36;
    double topHi = 80;
    double minGap = 8;
    int notes = 4;
};

Texture chooseTexture(Rng& rng, const EngineProfile& prof, double spread) {
    const auto& v = prof.voicing;
    std::vector<std::pair<int, double>> w;
    {
        CountWeights a = v.tightNotes, b = v.wideNotes, m{};
        double t = 0;
        for (size_t k = 0; k < m.size(); ++k) { m[k] = std::max(0.0, (1 - spread) * a[k] + spread * b[k]); t += m[k]; }
        for (size_t k = 0; k < m.size(); ++k) w.emplace_back(int(k), t > 0 ? m[k] / t : 0);
    }
    int n = weightedChoice(rng, w);
    if (n <= 0) n = 4;
    Texture tex;
    tex.doubled = spread < 0.6 && rng.random() < v.octaveDoubledBassProb * (1 - spread);
    tex.nUpper = std::max(spread < 0.6 ? 3 : 2, std::min(5, n - 1 - (tex.doubled ? 1 : 0)));
    tex.maxSpan = (30 + (v.wideMaxSpan - 30) * spread) * v.spanScale;
    tex.topHi = kTopHiTight + (kTopHiWide - kTopHiTight) * spread;
    tex.minGap = 7 + 5 * spread;
    tex.notes = 1 + (tex.doubled ? 1 : 0) + tex.nUpper;
    return tex;
}

int chooseBass(int rootPc, int prevBass, double center) {
    const int hi = prevBass >= 0 ? kBassHi : 47;          // first chord starts low (C2..B2)
    const double ref = prevBass >= 0 ? double(prevBass) : center;
    int best = -1;
    double bestD = 1e9;
    for (int p = kBassLo; p <= hi; ++p) {
        if (p % 12 != rootPc) continue;
        double d = std::abs(p - ref);
        if (d < bestD) { bestD = d; best = p; }           // ties keep the lower pitch
    }
    return best;
}

double motionLogp(int prevTop, int top, const std::array<double, 5>& pref) {
    if (prevTop < 0) return 0.0;
    int d = std::abs(top - prevTop);
    double p = pref[size_t(std::min(d, 4))];
    if (d > 5) p *= 0.4;
    if (d > 9) p *= 0.2;
    return std::log(std::max(p, 1e-6));
}

int mud(const std::vector<int>& notes) {
    int s = 0;
    for (size_t k = 0; k + 1 < notes.size(); ++k) {
        int a = notes[k], b = notes[k + 1];
        if (b - a < 3 && a < 55) ++s;
        if (b - a < 5 && a < 48) ++s;
    }
    return s;
}

std::vector<int> fullNotes(int bass, const Texture& tex, const std::vector<int>& ups) {
    std::vector<int> n{bass};
    if (tex.doubled) n.push_back(bass + 12);
    n.insert(n.end(), ups.begin(), ups.end());
    return n;
}

int pcMod(int x) { return ((x % 12) + 12) % 12; }

std::vector<int> firstVoicing(Rng& rng, const Chord& chord, int rootPc, int bass, const Texture& tex, double spread) {
    auto rankFirst = [](Role r) {
        switch (r) { case Role::Third: case Role::Sus: return 0; case Role::Color: return 1;
                     case Role::Fifth: return 2; default: return 3; }
    };
    auto rankOrder = [](Role r) {
        switch (r) { case Role::Root: return 0; case Role::Fifth: return 1; case Role::Third: case Role::Sus: return 2;
                     default: return 3; }
    };
    auto rl = roles(chord.quality);
    std::stable_sort(rl.begin(), rl.end(), [&](const RoleTone& a, const RoleTone& b) { return rankFirst(a.role) < rankFirst(b.role); });
    const int k = tex.nUpper;
    std::vector<RoleTone> chosen;
    if (int(rl.size()) < k) { auto twice = rl; twice.insert(twice.end(), rl.begin(), rl.end()); rl = twice; }
    for (int j = 0; j < k && j < int(rl.size()); ++j) chosen.push_back(rl[size_t(j)]);

    const double floor = bass + tex.minGap;
    bool have = false;
    double bestScore = 0;
    std::vector<int> best;
    for (int c = 0; c < kFirstCandidates; ++c) {
        auto order = chosen;
        rng.shuffle(order);
        std::vector<double> keys;
        for (auto& r : order) keys.push_back(rankOrder(r.role) + rng.random() * (1.6 - spread));
        std::vector<size_t> ix(order.size());
        std::iota(ix.begin(), ix.end(), 0);
        std::stable_sort(ix.begin(), ix.end(), [&](size_t a, size_t b) { return keys[a] < keys[b]; });

        std::vector<int> ups;
        double cur = std::max(floor, double(bass + 12 + (tex.doubled ? 3 : 0))) + rng.uniform(-2, 3);
        for (size_t i = 0; i < ix.size(); ++i) {
            const RoleTone& r = order[ix[i]];
            if (i) {
                double gTight = rng.uniform(2, 5);
                double gWide = rng.uniform(10, 17) * (1.0 - 0.45 * double(i) / std::max(k - 1, 1));
                cur = ups.back() + gTight + (gWide - gTight) * spread;
            }
            int p = int(std::ceil(cur));
            while (pcMod(p) != pcMod(rootPc + r.semis)) ++p;
            ups.push_back(p);
        }
        std::sort(ups.begin(), ups.end());
        ups.erase(std::unique(ups.begin(), ups.end()), ups.end());
        auto notes = fullNotes(bass, tex, ups);
        double span = notes.back() - notes.front(), top = notes.back();
        double s = -std::max(0.0, span - tex.maxSpan) * 0.8 - std::max(0.0, top - tex.topHi) * 0.8;
        s -= std::max(0.0, 62 - top) * 0.5;
        s -= 1.5 * mud(notes) + (int(ups.size()) == k ? 0 : 2);
        s += rng.random() * 0.4;
        if (!have || s > bestScore) { have = true; bestScore = s; best = ups; }
    }
    return best;
}

bool leadVoicing(Rng& rng, const Chord& chord, int rootPc, int bass, const std::vector<int>& prevUps,
                 const Texture& tex, const std::array<double, 5>& pref, std::vector<int>& result) {
    std::map<int, Role> pcs;                              // later intervals overwrite, like the dict
    for (auto& r : roles(chord.quality)) pcs[pcMod(rootPc + r.semis)] = r.role;
    std::set<int> defining, colors;
    for (auto& kv : pcs) {
        if (kv.second == Role::Third || kv.second == Role::Sus) defining.insert(kv.first);
        if (kv.second == Role::Color) colors.insert(kv.first);
    }
    const double floor = bass + (tex.doubled ? 15.0 : tex.minGap);

    std::vector<std::vector<int>> options;
    for (int p : prevUps) {
        std::vector<int> near;
        for (int q = p - 6; q <= p + 6; ++q) if (pcs.count(pcMod(q))) near.push_back(q);
        std::stable_sort(near.begin(), near.end(), [&](int a, int b) { return std::abs(a - p) < std::abs(b - p); });
        if (near.size() > 3) near.resize(3);
        if (near.empty()) near.push_back(p);
        options.push_back(near);
    }
    std::vector<int> prevSorted = prevUps;
    std::sort(prevSorted.begin(), prevSorted.end());
    const int prevTop = prevUps.back();

    bool have = false;
    double bestScore = 0;
    std::vector<size_t> pos(options.size(), 0);
    for (;;) {
        std::vector<int> ups;
        for (size_t v = 0; v < options.size(); ++v) ups.push_back(options[v][pos[v]]);
        std::sort(ups.begin(), ups.end());
        bool ok = std::adjacent_find(ups.begin(), ups.end()) == ups.end()
                  && ups.front() >= floor && ups.back() <= tex.topHi + 2;
        if (ok) {
            std::set<int> got;
            for (int q : ups) got.insert(pcMod(q));
            bool hasDefining = defining.empty();
            for (int d : defining) if (got.count(d)) hasDefining = true;
            if (hasDefining) {
                int move = 0;
                for (size_t k = 0; k < ups.size(); ++k) move += std::abs(prevSorted[k] - ups[k]);
                int gotColors = 0;
                for (int c : colors) if (got.count(c)) ++gotColors;
                double s = -0.45 * move;
                s += 1.6 * motionLogp(prevTop, ups.back(), pref);
                s += 0.6 * double(got.size()) + 0.5 * gotColors;
                s -= 0.5 * double(ups.size() - got.size());
                auto notes = fullNotes(bass, tex, ups);
                s -= 1.5 * mud(notes);
                s -= std::max(0.0, double(notes.back() - notes.front()) - tex.maxSpan) * 0.6;
                s += rng.random() * 0.35;
                if (!have || s > bestScore) { have = true; bestScore = s; result = ups; }
            }
        }
        // odometer, last voice fastest (itertools.product order)
        int v = int(options.size()) - 1;
        while (v >= 0) {
            if (++pos[size_t(v)] < options[size_t(v)].size()) break;
            pos[size_t(v)] = 0;
            --v;
        }
        if (v < 0) break;
    }
    return have;
}

std::vector<Voice> labelVoices(int bass, const Texture& tex, const std::vector<int>& ups, Quality q, int rootPc) {
    std::vector<Voice> out{{bass, Role::Bass}};
    if (tex.doubled) out.push_back({bass + 12, Role::BassDouble});
    for (int p : ups) {
        Role r = Role::Root;
        for (int iv : qualityIntervals(q))
            if (pcMod(rootPc + iv) == pcMod(p)) { r = roleOfInterval(iv); break; }
        out.push_back({p, r});
    }
    return out;
}

} // namespace

void voiceProgression(Rng& rng, const EngineProfile& prof, Progression& prog, double spread) {
    spread = std::clamp(spread, 0.0, 1.0);
    const auto& v = prof.voicing;
    Texture tex = chooseTexture(rng, prof, spread);
    const double center = std::max(double(kBassLo + 2), std::min(44.0, v.bassCenter));
    int prevBass = -1, prevDeg = -1;
    std::vector<int> prevUps;
    std::map<std::tuple<int, int, int>, std::vector<Voice>> seen;   // loops repeat identically

    for (auto& c : prog.chords) {
        auto key = std::make_tuple(prevDeg, idx(c.degree), idx(c.quality));
        if (prevDeg >= 0) {
            auto it = seen.find(key);
            if (it != seen.end()) {
                c.voicing = it->second;
                prevBass = c.voicing[0].pitch;
                prevUps.clear();
                for (size_t k = tex.doubled ? 2 : 1; k < c.voicing.size(); ++k) prevUps.push_back(c.voicing[k].pitch);
                prevDeg = idx(c.degree);
                continue;
            }
        }
        const int rootPc = degreeRootPc(c.degree, prog.tonicPc);
        const int bass = chooseBass(rootPc, prevBass, center);
        std::vector<int> ups;
        bool led = !prevUps.empty() && leadVoicing(rng, c, rootPc, bass, prevUps, tex, v.topMotionPref, ups);
        if (!led) ups = firstVoicing(rng, c, rootPc, bass, tex, spread);
        c.voicing = labelVoices(bass, tex, ups, c.quality, rootPc);
        if (prevDeg >= 0) seen[key] = c.voicing;
        prevBass = bass;
        prevUps = ups;
        prevDeg = idx(c.degree);
    }
    prog.notesPerChord = tex.notes;
    prog.doubledBass = tex.doubled;
}

} // namespace nodes::detail

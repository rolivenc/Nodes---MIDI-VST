// Progression engine v0.2 (C++ port of engine/progression.py).
//
// Structure first, then chords:
//   FORM  Loop     -> a 2-4 chord cell repeated to fill the bars (optional turnaround on the last pass)
//         Anchored -> a walk that keeps returning to a home chord (07_SK_Fm_breakdown shape)
//   One steady chord rate per progression, one colour per degree, never the same root twice in a row,
//   pad-friendly qualities only.
#include "Internal.h"
#include <algorithm>
#include <map>

namespace nodes::detail {

namespace {

using D = Degree;
constexpr int kNone = -1;

const std::vector<D> kPad = {D::i, D::bII, D::III, D::iv, D::v, D::VI, D::VII};

bool isPad(int d) {
    for (D p : kPad) if (idx(p) == d) return true;
    return false;
}

bool padQualityAllowed(D d, Quality q) {
    switch (q) {
        case Quality::m: case Quality::m7: case Quality::m9: case Quality::madd9: case Quality::maj:
        case Quality::maj7: case Quality::maj9: case Quality::add9: case Quality::six: case Quality::m6:
            return true;
        default: break;
    }
    if ((d == D::VII || d == D::v) && q == Quality::sus7_4) return true;
    if (d == D::V && (q == Quality::maj || q == Quality::dom7)) return true;
    return false;
}

double signature(D a, D b) {
    struct S { D a, b; double m; };
    static const S moves[] = {
        {D::i, D::VI, 1.4}, {D::VI, D::i, 1.4}, {D::VI, D::iv, 1.3}, {D::i, D::III, 1.2}, {D::III, D::VI, 1.2},
        {D::iv, D::i, 1.3}, {D::v, D::VI, 1.3}, {D::VI, D::VII, 1.15}, {D::VII, D::i, 1.15},
        {D::VI, D::bII, 1.2}, {D::bII, D::iv, 1.2}};
    for (auto& s : moves) if (s.a == a && s.b == b) return s.m;
    return 1.0;
}

std::vector<std::pair<int, double>> sectionRates(Section s) {
    switch (s) {
        case Section::Intro:     return {{4, 0.7}, {8, 0.3}};
        case Section::Breakdown: return {{4, 0.75}, {8, 0.25}};
        case Section::Build:     return {{4, 0.5}, {2, 0.5}};
        case Section::Drop:      return {{4, 0.6}, {2, 0.4}};
    }
    return {{4, 1.0}};
}

double sectionDegreeMult(Section s, D d) {
    switch (s) {
        case Section::Intro:     return d == D::VII ? 0.85 : 1.0;
        case Section::Breakdown: return d == D::VI ? 1.2 : d == D::III ? 1.15 : 1.0;
        case Section::Build:     return d == D::VII ? 1.2 : d == D::v ? 1.1 : 1.0;
        case Section::Drop:      return d == D::i ? 1.15 : (d == D::VI || d == D::iv) ? 1.1 : 1.0;
    }
    return 1.0;
}

double degreeMult(D d, Section section, double mood, double tension, bool phrygian) {
    double m = sectionDegreeMult(section, d);
    const bool dark = d == D::i || d == D::iv || d == D::v || d == D::bII;
    const bool bright = d == D::VI || d == D::III || d == D::VII;
    if (dark) m *= 1.0 + (0.5 - mood) * 0.8;
    else if (bright) m *= 1.0 + (mood - 0.5) * 0.8;
    if (d == D::v || d == D::VII || d == D::bII) m *= 0.6 + tension * 0.8;
    if (d == D::i) m *= 1.3 - tension * 0.6;
    if (d == D::bII && phrygian) m *= 12.0;
    return std::max(m, 0.0);
}

struct Ctx {
    Rng& rng;
    DegreeWeights mult{};
    std::array<DegreeWeights, kNumDegrees> T{};   // rows: any degree; columns: pad degrees only
    DegreeWeights start{};

    Ctx(Rng& r, const EngineProfile& prof, const GenerateParams& gp) : rng(r) {
        for (D d : kPad) mult[size_t(idx(d))] = degreeMult(d, gp.section, gp.mood, gp.tension, gp.phrygian);
        for (D a : kAllDegrees)
            for (D b : kPad)
                T[size_t(idx(a))][size_t(idx(b))] = prof.transitions[size_t(idx(a))][size_t(idx(b))] * signature(a, b);
        for (D d : kPad) start[size_t(idx(d))] = prof.start[size_t(idx(d))] * mult[size_t(idx(d))];
    }

    double t(int a, int b) const { return (a < 0 || b < 0) ? 0.0 : T[size_t(a)][size_t(b)]; }

    /// Weighted next degree after prev (kNone = opening chord), never repeating prev;
    /// optionally must lead into `into`.
    int nxt(int prev, const std::vector<int>& avoid = {}, int into = kNone) {
        std::vector<std::pair<int, double>> w;
        bool anyPositive = false;
        for (D dd : kPad) {
            int d = idx(dd);
            if (d == prev || std::find(avoid.begin(), avoid.end(), d) != avoid.end()) continue;
            double v = (prev != kNone ? t(prev, d) : start[size_t(d)]) * mult[size_t(d)];
            if (into != kNone) v *= (d != into) ? (t(d, into) + 0.03) : 0.0;
            w.emplace_back(d, v);
            if (v > 0) anyPositive = true;
        }
        if (!anyPositive) {
            w.clear();
            for (D dd : kPad) if (idx(dd) != prev) w.emplace_back(idx(dd), 1.0);
        }
        return weightedChoice(rng, w);
    }
};

std::vector<int> makeCell(Ctx& ctx, Rng& rng, int n) {
    bool haveBest = false;
    double bestScore = 0;
    std::vector<int> best;
    for (int attempt = 0; attempt < 40; ++attempt) {
        std::vector<int> cell{ctx.nxt(kNone)};
        for (int i = 1; i < n; ++i) {
            const bool last = i == n - 1;
            int into = last ? cell[0] : kNone;
            std::vector<int> avoid;
            if (last && n > 2) avoid.push_back(cell[0]);
            cell.push_back(ctx.nxt(cell.back(), avoid, into));
        }
        std::vector<int> uniq = cell;
        std::sort(uniq.begin(), uniq.end());
        int distinct = int(std::unique(uniq.begin(), uniq.end()) - uniq.begin());
        if (distinct == n || (n >= 4 && distinct >= 3)) {
            double s = ctx.t(cell.back(), cell[0]) + rng.random() * 0.05;
            if (!haveBest || s > bestScore) { haveBest = true; bestScore = s; best = cell; }
            if (rng.random() < 0.5) break;
        }
    }
    if (haveBest) return best;
    int a = ctx.nxt(kNone);
    int b = ctx.nxt(kNone);
    return {a, b};
}

std::vector<int> anchored(Ctx& ctx, Rng& rng, int slots) {
    int home = weightedChoice<int>(rng, {{idx(D::VI), 0.45}, {idx(D::i), 0.4}, {idx(D::iv), 0.15}});
    std::vector<int> seq{home};
    int since = 0;
    while (int(seq.size()) < slots) {
        int prev = seq.back();
        since = (prev == home) ? 0 : since + 1;
        if (prev != home && rng.random() < (since == 1 ? 0.4 : 0.85)) {
            seq.push_back(home);
            continue;
        }
        seq.push_back(ctx.nxt(prev));
    }
    // don't end on home (so the loop restarts on it); lead back into it
    if (slots > 2 && seq.back() == home)
        seq.back() = ctx.nxt(seq[seq.size() - 2], {home}, home);
    return seq;
}

Quality chooseQuality(Rng& rng, const EngineProfile& prof, D degree, double complexity) {
    std::vector<std::pair<int, double>> w;
    if (prof.hasColors[size_t(idx(degree))]) {
        const auto& colors = prof.colors[size_t(idx(degree))];
        for (int qi = 0; qi < kNumQualities; ++qi) {
            double p = colors[size_t(qi)];
            if (p <= 0) continue;
            Quality q = Quality(qi);
            if (!padQualityAllowed(degree, q) || !qualityFitsDegree(degree, q)) continue;
            double k = isExtended(q) ? (0.4 + complexity * 1.2) : (1.6 - complexity * 1.2);
            if (degree == D::i && isExtended(q)) k *= 0.8;
            w.emplace_back(qi, p * std::max(k, 0.05));
        }
    }
    if (w.empty()) return isLowerDegree(degree) ? Quality::m : Quality::maj;
    return Quality(weightedChoice(rng, w));
}

int chooseRate(Rng& rng, Section section, int totalBeats) {
    std::vector<std::pair<int, double>> opts;
    for (auto& rw : sectionRates(section)) if (totalBeats % rw.first == 0) opts.push_back(rw);
    if (opts.empty()) opts = {{4, 1.0}};
    return weightedChoice(rng, opts);
}

} // namespace

void buildProgression(Rng& rng, const EngineProfile& prof, const GenerateParams& gp, Progression& out) {
    Ctx ctx(rng, prof, gp);
    const int bars = std::max(1, gp.bars);
    const int total = bars * 4;
    int rate = chooseRate(rng, gp.section, total);
    if (!gp.locks.empty() && rate > 4) rate = 4;   // locks are per bar
    const int slots = total / rate;

    Form form = gp.form;
    if (form == Form::Random)
        form = Form(weightedChoice<int>(rng, {{int(Form::Loop), 0.6}, {int(Form::Anchored), 0.4}}));
    if (slots <= 2) form = Form::Loop;

    std::vector<int> degs;
    if (form == Form::Loop) {
        int n = weightedChoice<int>(rng, {{2, 0.15 + 0.1 * prof.style}, {3, 0.1}, {4, 0.75}});
        n = std::min(n, slots);
        while (n > 1 && slots % n) --n;
        std::vector<int> cell = makeCell(ctx, rng, slots >= 2 ? std::max(n, 2) : 1);
        for (int s = 0; s < slots; ++s) degs.push_back(cell[size_t(s) % cell.size()]);
        // turnaround on the last pass: swap the final chord for something that still leads home
        if (slots >= 2 * int(cell.size()) && cell.size() >= 3 && rng.random() < 0.35)
            degs.back() = ctx.nxt(degs[degs.size() - 2], {degs.back(), cell[0]}, cell[0]);
    } else {
        degs = anchored(ctx, rng, slots);
    }

    // builds push into the drop
    if (gp.section == Section::Build && slots >= 2 && rng.random() < 0.7) {
        degs.back() = weightedChoice<int>(rng, {{idx(D::VII), 0.55}, {idx(D::V), 0.3}, {idx(D::v), 0.15}});
        if (degs.back() == degs[degs.size() - 2])
            degs[degs.size() - 2] = ctx.nxt(slots > 2 ? degs[degs.size() - 3] : kNone, {degs.back()});
    }

    // locks: override, then re-fit the unlocked neighbours
    std::map<int, const ChordLock*> lockedSlots;    // ordered by slot
    std::vector<int> lockOrder;                     // slots in the order the locks were given
    for (const auto& lk : gp.locks) {
        int s = lk.bar * 4 / rate;
        if (s >= 0 && s < slots) {
            if (!lockedSlots.count(s)) lockOrder.push_back(s);
            lockedSlots[s] = &lk;
            degs[size_t(s)] = idx(lk.degree);
        }
    }
    for (int s : lockOrder) {
        for (int nb : {s - 1, s + 1}) {
            if (nb < 0 || nb >= slots || lockedSlots.count(nb)) continue;
            int prev = nb > 0 ? degs[size_t(nb - 1)] : kNone;
            int into = nb + 1 < slots ? degs[size_t(nb + 1)] : kNone;
            std::vector<int> avoid;
            if (into != kNone) avoid.push_back(into);
            degs[size_t(nb)] = ctx.nxt(prev, avoid, into);
        }
    }

    // one colour per degree for the whole progression
    std::array<int, kNumDegrees> colour;
    colour.fill(-1);
    for (int s : lockOrder) {
        const ChordLock* lk = lockedSlots[s];
        if (lk->quality) colour[size_t(idx(lk->degree))] = idx(*lk->quality);
    }

    out.chords.clear();
    out.form = form;
    out.rateBeats = rate;
    for (int s = 0; s < slots; ++s) {
        D d = D(degs[size_t(s)]);
        if (colour[size_t(idx(d))] < 0)
            colour[size_t(idx(d))] = idx(chooseQuality(rng, prof, d, gp.complexity));
        Chord c;
        c.degree = d;
        c.quality = Quality(colour[size_t(idx(d))]);
        c.startBeats = double(s * rate);
        c.lengthBeats = double(rate);
        c.locked = lockedSlots.count(s) > 0;
        out.chords.push_back(c);
    }
    (void)isPad;
}

} // namespace nodes::detail

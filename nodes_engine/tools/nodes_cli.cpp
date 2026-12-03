// Nodes engine — command-line test tool (C++ port of sk_generator/cli.py v0.2).
//
//   nodes_cli --random --count 20
//   nodes_cli --key F --section breakdown --bars 8 --count 20
//   nodes_cli --key Eb --mood dark --phrygian --spread 0.9 --lock 1=i:m9,5=VI:maj7
//   nodes_cli --random --count 20 --notes 4          (note-count knob, e.g. for the minilogue / Matriarch)
//   nodes_cli --stats 400                            (voice-leading stats, no files)
#include "nodes/Generator.h"
#include "nodes/MidiFile.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace nodes;

static const char* kVersion = "0.3 (C++ engine)";
static const std::vector<std::pair<std::string, double>> kFavTonics = {
    {"F", .2}, {"Eb", .17}, {"C", .16}, {"Bb", .14}, {"E", .1}, {"D", .09}, {"G", .08}, {"Ab", .06}};

struct Args {
    std::string key;
    GenerateParams p;
    bool sectionGiven = false;
    int count = 20;
    long long seed = -1;
    double bpm = 150;
    bool ab = false, random = false;
    int notes = 0;
    int stats = 0;
    std::string out, profiles, lockText;
};

[[noreturn]] static void usage(int code) {
    std::cout <<
R"(Nodes chord engine )" << kVersion << R"(

  --key K            minor tonic (F, Eb, C#...). Default: random favourite key
  --section S        intro | breakdown | build | drop            (default intro)
  --form F           loop | anchored                             (default random)
  --mood M           0 dark .. 1 euphoric, or dark|moody|neutral|emotional|euphoric (default moody)
  --phrygian         boost bII
  --spread X         0 tight .. 1 deadmau5-wide                  (default 0.3)
  --style X          0 genre baseline .. 1 Soundkiller           (default 1)
  --complexity X     0 triads .. 1 extended                      (default 0.6)
  --tension X        0 restful .. 1 tense                        (default 0.4)
  --lock SPEC        lock chords by bar: 1=i:m9,5=VI (degree[:quality], 1-based bars)
  --notes N          note-count knob: thin/fill every chord to N notes (2-8, 0 = auto)
  --bars N --count N --seed N --bpm X
  --ab               also render each idea in genre-baseline style
  --random           randomize section, form, mood, spread, style, complexity, tension, phrygian, bars
  --stats N          print voice-leading stats over N random progressions (no files)
  --profiles DIR     folder with the two profile JSONs
  --out DIR          output folder (default ./out)
)";
    std::exit(code);
}

static double parseMood(const std::string& s) {
    if (s == "dark") return 0.15;
    if (s == "moody") return 0.35;
    if (s == "neutral") return 0.5;
    if (s == "emotional") return 0.6;
    if (s == "euphoric") return 0.85;
    return std::atof(s.c_str());
}

static std::vector<ChordLock> parseLocks(const std::string& s) {
    std::vector<ChordLock> out;
    std::stringstream ss(s);
    std::string part;
    while (std::getline(ss, part, ',')) {
        auto eq = part.find('=');
        if (eq == std::string::npos) { std::cerr << "bad --lock part: " << part << "\n"; std::exit(2); }
        ChordLock lk;
        lk.bar = std::atoi(part.substr(0, eq).c_str()) - 1;
        std::string spec = part.substr(eq + 1), deg = spec, q;
        auto colon = spec.find(':');
        if (colon != std::string::npos) { deg = spec.substr(0, colon); q = spec.substr(colon + 1); }
        if (!degreeFromName(deg, lk.degree)) {
            std::cerr << "lock degree must be one of i bII III iv v V VI VII vii I, got " << deg << "\n";
            std::exit(2);
        }
        if (!q.empty()) {
            Quality qq;
            if (!qualityFromName(q, qq)) { std::cerr << "unknown quality: " << q << "\n"; std::exit(2); }
            lk.quality = qq;
        }
        out.push_back(lk);
    }
    return out;
}

static Args parseArgs(int argc, char** argv) {
    Args a;
    a.p.mood = 0.35;
    for (int i = 1; i < argc; ++i) {
        std::string k = argv[i];
        auto val = [&]() -> std::string {
            if (i + 1 >= argc) { std::cerr << k << " needs a value\n"; std::exit(2); }
            return argv[++i];
        };
        if (k == "-h" || k == "--help") usage(0);
        else if (k == "--key") a.key = val();
        else if (k == "--section") { if (!sectionFromName(val(), a.p.section)) usage(2); a.sectionGiven = true; }
        else if (k == "--form") { auto f = val(); a.p.form = f == "loop" ? Form::Loop : f == "anchored" ? Form::Anchored : Form::Random; }
        else if (k == "--mood") a.p.mood = parseMood(val());
        else if (k == "--phrygian") a.p.phrygian = true;
        else if (k == "--spread") a.p.spread = std::atof(val().c_str());
        else if (k == "--style") a.p.style = std::atof(val().c_str());
        else if (k == "--complexity") a.p.complexity = std::atof(val().c_str());
        else if (k == "--tension") a.p.tension = std::atof(val().c_str());
        else if (k == "--lock") { a.lockText = val(); a.p.locks = parseLocks(a.lockText); }
        else if (k == "--notes") a.notes = std::atoi(val().c_str());
        else if (k == "--bars") a.p.bars = std::atoi(val().c_str());
        else if (k == "--count") a.count = std::atoi(val().c_str());
        else if (k == "--seed") a.seed = std::atoll(val().c_str());
        else if (k == "--bpm") a.bpm = std::atof(val().c_str());
        else if (k == "--ab") a.ab = true;
        else if (k == "--random") a.random = true;
        else if (k == "--stats") a.stats = std::atoi(val().c_str());
        else if (k == "--profiles") a.profiles = val();
        else if (k == "--out") a.out = val();
        else { std::cerr << "unknown option " << k << "\n"; usage(2); }
    }
    return a;
}

static std::string fmt(double x) {
    std::ostringstream o;
    o << std::setprecision(4) << x;
    return o.str();
}

static double round2(double x) { return std::round(x * 100.0) / 100.0; }

/// Same per-idea randomisation as cli.py --random.
static void randomize(GenerateParams& p, int& bars, uint64_t seed, Form fixedForm, bool ab, double& style) {
    Rng r(seed * 7919 + 1);
    const Section secs[4] = {Section::Intro, Section::Breakdown, Section::Build, Section::Drop};
    p.section = secs[r.below(4)];
    p.form = fixedForm != Form::Random ? fixedForm : (r.below(2) ? Form::Anchored : Form::Loop);
    p.mood = round2(r.uniform(0, 1));
    double s1 = r.uniform(0, .4), s2 = r.uniform(.3, .7), s3 = r.uniform(.7, 1.0);
    double opts[3] = {s1, s2, s3};
    p.spread = round2(opts[r.below(3)]);
    p.complexity = round2(r.uniform(.3, 1.0));
    p.tension = round2(r.uniform(.1, .9));
    p.phrygian = r.random() < 0.2;
    const int barOpts[4] = {4, 8, 8, 16};
    bars = barOpts[r.below(4)];
    if (!ab) style = round2(r.uniform(.5, 1.0));
}

static std::vector<int> chordPitches(const Chord& c, int notes, int tonicPc) {
    return notes > 0 ? withNoteCount(c, notes, tonicPc) : c.pitches();
}

static int runStats(const ProfileSet& profiles, const Args& a) {
    const int n = a.stats;
    long changes = 0, holdOrStep = 0, shared = 0, chords = 0;
    double spanSum = 0, notesSum = 0;
    std::vector<long> degCount(kNumDegrees, 0), qCount(kNumQualities, 0);
    uint64_t base = a.seed >= 0 ? uint64_t(a.seed) : 12345;
    for (int k = 0; k < n; ++k) {
        GenerateParams p = a.p;
        int bars = p.bars;
        double style = p.style;
        randomize(p, bars, base + uint64_t(k), a.p.form, false, style);
        p.bars = bars; p.style = style; p.seed = base + uint64_t(k);
        p.tonicPc = k % 12;
        Progression prog = generate(profiles, p);
        std::vector<int> prev;
        for (auto& c : prog.chords) {
            auto cur = chordPitches(c, a.notes, prog.tonicPc);
            spanSum += cur.back() - cur.front();
            notesSum += double(cur.size());
            ++chords;
            ++degCount[size_t(idx(c.degree))];
            ++qCount[size_t(idx(c.quality))];
            if (!prev.empty()) {
                ++changes;
                if (std::abs(cur.back() - prev.back()) <= 2) ++holdOrStep;
                std::multiset<int> ps(prev.begin(), prev.end());
                for (int x : cur) { auto it = ps.find(x); if (it != ps.end()) { ++shared; ps.erase(it); } }
            }
            prev = cur;
        }
    }
    std::cout << "progressions: " << n << "  chords: " << chords << "\n"
              << "top note holds or moves <= 2 st: " << fmt(100.0 * holdOrStep / std::max(1L, changes)) << "%\n"
              << "shared notes per change: " << fmt(double(shared) / std::max(1L, changes)) << "\n"
              << "avg span (semitones): " << fmt(spanSum / std::max(1L, chords)) << "\n"
              << "avg notes per chord: " << fmt(notesSum / std::max(1L, chords)) << "\n";
    std::cout << "degrees:";
    for (int d = 0; d < kNumDegrees; ++d)
        if (degCount[size_t(d)]) std::cout << " " << degreeName(Degree(d)) << " " << fmt(100.0 * degCount[size_t(d)] / chords) << "%";
    std::cout << "\nqualities:";
    for (int q = 0; q < kNumQualities; ++q)
        if (qCount[size_t(q)]) std::cout << " " << qualityName(Quality(q)) << " " << fmt(100.0 * qCount[size_t(q)] / chords) << "%";
    std::cout << "\n";
    return 0;
}

static std::string findProfiles(const std::string& given, const char* argv0) {
    std::vector<fs::path> tries;
    if (!given.empty()) tries.push_back(given);
    std::error_code ec;
    fs::path exe = fs::absolute(argv0, ec).parent_path();
    tries.push_back(exe / "profiles");
    tries.push_back(fs::current_path() / "profiles");
    tries.push_back(exe / ".." / "profiles");
    tries.push_back(exe / ".." / ".." / "profiles");
    for (auto& t : tries)
        if (fs::exists(t / "soundkiller_melodic_dubstep_profile.json", ec)) return t.string();
    return given.empty() ? "profiles" : given;
}

int main(int argc, char** argv) {
    Args a = parseArgs(argc, argv);

    ProfileSet profiles;
    std::string err, profDir = findProfiles(a.profiles, argv[0]);
    if (!profiles.loadFromFolder(profDir, err)) { std::cerr << err << "\n"; return 1; }

    if (a.stats > 0) return runStats(profiles, a);

    uint64_t baseSeed;
    if (a.seed >= 0) baseSeed = uint64_t(a.seed);
    else { Rng t(uint64_t(std::time(nullptr)) ^ 0xA5A5ull); baseSeed = uint64_t(t.below(1000000)); }

    char stamp[32];
    std::time_t now = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&now));
    const std::string label = a.random ? "random" : sectionName(a.p.section);
    fs::path outRoot = a.out.empty() ? fs::current_path() / "out" : fs::path(a.out);
    fs::path runDir = outRoot / (std::string(stamp) + "_" + label + "_s" + std::to_string(baseSeed));
    fs::create_directories(runDir);

    std::vector<std::pair<std::string, double>> styles = {{"SK", a.p.style}};
    if (a.ab) styles.push_back({"GENRE", 0.0});

    std::ostringstream log;
    log << "Nodes chord engine v" << kVersion << "\n"
        << "section=" << sectionName(a.p.section) << " form=" << formName(a.p.form) << " mood=" << fmt(a.p.mood)
        << " phrygian=" << (a.p.phrygian ? "True" : "False") << " spread=" << fmt(a.p.spread) << " style=" << fmt(a.p.style)
        << " complexity=" << fmt(a.p.complexity) << " tension=" << fmt(a.p.tension) << " bars=" << a.p.bars
        << " bpm=" << fmt(a.bpm) << " seed=" << baseSeed << " notes=" << (a.notes > 0 ? std::to_string(a.notes) : "auto")
        << " locks=" << (a.lockText.empty() ? "-" : a.lockText) << "\n";
    if (a.random) log << "RANDOM MODE: settings picked per idea (see each entry)\n";
    log << "\n";

    Rng keyRng(baseSeed);
    int written = 0;
    for (int i = 0; i < a.count; ++i) {
        const uint64_t seed = baseSeed + uint64_t(i);
        std::string key = a.key.empty() ? weightedChoice(keyRng, kFavTonics) : a.key;
        int tonic = parseKey(key);
        if (tonic < 0) { std::cerr << "Unknown key: " << key << "\n"; return 2; }
        std::string kname = std::string(kNoteNames[tonic]) + "m";

        GenerateParams p = a.p;
        p.tonicPc = tonic;
        p.seed = seed;
        auto ideaStyles = styles;
        if (a.random) {
            int bars = p.bars;
            double st = p.style;
            randomize(p, bars, seed, a.p.form, a.ab, st);
            p.bars = bars;
            if (!a.ab) ideaStyles = {{"SK", st}};
        }

        for (auto& [tag, style] : ideaStyles) {
            p.style = style;
            Progression prog = generate(profiles, p);
            char num[16];
            std::snprintf(num, sizeof num, "%02d", i + 1);
            std::string stem = std::string(num) + "_" + tag + "_" + kname + "_" + sectionName(p.section);

            MidiTrackData tr{"Chords", 0, {}};
            for (auto& c : prog.chords)
                for (int pitch : chordPitches(c, a.notes, prog.tonicPc))
                    tr.notes.push_back({pitch, c.startBeats, c.lengthBeats, 100});
            if (!writeMidiFile((runDir / (stem + ".mid")).string(), a.bpm, stem, {tr})) {
                std::cerr << "could not write " << stem << ".mid\n";
                return 1;
            }
            ++written;

            std::string names, romans;
            for (size_t k = 0; k < prog.chords.size(); ++k) {
                const Chord& c = prog.chords[k];
                if (k) { names += " - "; romans += " - "; }
                names += chordName(c.degree, c.quality, prog.tonicPc) + (c.locked ? "*" : "");
                romans += romanName(c.degree, c.quality);
            }
            const double barsPerChord = prog.rateBeats / 4.0;
            auto first = chordPitches(prog.chords[0], a.notes, prog.tonicPc);
            log << stem << "  (seed " << seed << ")  form=" << formName(prog.form) << "  " << fmt(barsPerChord)
                << " bar/chord  " << first.size() << " notes"
                << (prog.doubledBass && a.notes <= 0 ? " (doubled bass)" : "") << "\n";
            if (a.random)
                log << "   bars=" << p.bars << " mood=" << fmt(p.mood) << " spread=" << fmt(p.spread)
                    << " style=" << fmt(style) << " complexity=" << fmt(p.complexity) << " tension=" << fmt(p.tension)
                    << " phrygian=" << (p.phrygian ? "True" : "False") << "\n";
            log << "   " << names << "\n   " << romans << "\n   voicing #1:";
            for (int x : first) log << " " << midiToName(x);
            log << "\n";
        }
        log << "\n";
    }

    std::ofstream(runDir / "summary.txt") << log.str();
    std::cout << log.str() << "\nWrote " << written << " ideas to " << runDir.string() << "\n";
    return 0;
}

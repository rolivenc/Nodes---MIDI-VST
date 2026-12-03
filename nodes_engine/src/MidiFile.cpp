#include "nodes/MidiFile.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace nodes {

namespace {

void be32(std::vector<uint8_t>& o, uint32_t v) { for (int s = 24; s >= 0; s -= 8) o.push_back(uint8_t(v >> s)); }
void be16(std::vector<uint8_t>& o, uint16_t v) { o.push_back(uint8_t(v >> 8)); o.push_back(uint8_t(v)); }

void vlq(std::vector<uint8_t>& o, uint32_t v) {
    uint8_t buf[5]; int n = 0;
    buf[n++] = uint8_t(v & 0x7F);
    while (v >>= 7) buf[n++] = uint8_t(0x80 | (v & 0x7F));
    while (n) o.push_back(buf[--n]);
}

void meta(std::vector<uint8_t>& o, uint8_t type, const std::vector<uint8_t>& data) {
    vlq(o, 0); o.push_back(0xFF); o.push_back(type); vlq(o, uint32_t(data.size()));
    o.insert(o.end(), data.begin(), data.end());
}

void chunk(std::vector<uint8_t>& out, const char* id, const std::vector<uint8_t>& body) {
    out.insert(out.end(), id, id + 4);
    be32(out, uint32_t(body.size()));
    out.insert(out.end(), body.begin(), body.end());
}

std::vector<uint8_t> text(const std::string& s) { return {s.begin(), s.end()}; }

} // namespace

std::vector<uint8_t> buildMidiFile(double bpm, const std::string& title, const std::vector<MidiTrackData>& tracks) {
    std::vector<uint8_t> out;
    std::vector<uint8_t> hdr;
    be16(hdr, 1); be16(hdr, uint16_t(tracks.size() + 1)); be16(hdr, kPpq);
    chunk(out, "MThd", hdr);

    {   // tempo track
        std::vector<uint8_t> t;
        meta(t, 0x03, text(title));
        uint32_t us = uint32_t(std::lround(60000000.0 / (bpm > 0 ? bpm : 150)));
        meta(t, 0x51, {uint8_t(us >> 16), uint8_t(us >> 8), uint8_t(us)});
        meta(t, 0x58, {4, 2, 24, 8});
        meta(t, 0x2F, {});
        chunk(out, "MTrk", t);
    }

    for (const auto& tr : tracks) {
        struct Ev { long tick; int order; uint8_t status, d1, d2; };
        std::vector<Ev> ev;
        const uint8_t ch = uint8_t(tr.channel & 0x0F);
        for (const auto& n : tr.notes) {
            long on = std::lround(n.startBeats * kPpq);
            long off = std::lround((n.startBeats + n.lengthBeats) * kPpq);
            uint8_t p = uint8_t(std::clamp(n.pitch, 0, 127));
            ev.push_back({on, 1, uint8_t(0x90 | ch), p, uint8_t(std::clamp(n.velocity, 1, 127))});
            ev.push_back({off, 0, uint8_t(0x80 | ch), p, 0});
        }
        // note-offs before note-ons at the same tick
        std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) {
            return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
        });
        std::vector<uint8_t> t;
        meta(t, 0x03, text(tr.name));
        long now = 0;
        for (const auto& e : ev) {
            vlq(t, uint32_t(e.tick - now));
            now = e.tick;
            t.push_back(e.status); t.push_back(e.d1); t.push_back(e.d2);
        }
        meta(t, 0x2F, {});
        chunk(out, "MTrk", t);
    }
    return out;
}

bool writeMidiFile(const std::string& path, double bpm, const std::string& title, const std::vector<MidiTrackData>& tracks) {
    auto bytes = buildMidiFile(bpm, title, tracks);
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    return bool(f);
}

} // namespace nodes

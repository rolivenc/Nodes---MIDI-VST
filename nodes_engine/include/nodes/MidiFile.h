#pragma once
// Tiny Standard MIDI File writer (type 1). The plugin will use juce::MidiFile instead;
// this keeps the engine + CLI dependency-free.
#include <cstdint>
#include <string>
#include <vector>

namespace nodes {

struct MidiNote {
    int pitch = 60;
    double startBeats = 0;
    double lengthBeats = 1;
    int velocity = 100;
};

struct MidiTrackData {
    std::string name;
    int channel = 0;
    std::vector<MidiNote> notes;
};

constexpr int kPpq = 480;

std::vector<uint8_t> buildMidiFile(double bpm, const std::string& title, const std::vector<MidiTrackData>& tracks);
bool writeMidiFile(const std::string& path, double bpm, const std::string& title, const std::vector<MidiTrackData>& tracks);

} // namespace nodes

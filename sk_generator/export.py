"""Write generated parts to .mid files (mido)."""
import mido

PPQ = 480


def _track(name, notes, channel=0):
    """notes: list of (pitch, start_beats, dur_beats, vel)."""
    tr = mido.MidiTrack()
    tr.append(mido.MetaMessage('track_name', name=name, time=0))
    events = []
    for p, s, d, v in notes:
        on = int(round(s * PPQ))
        off = int(round((s + d) * PPQ))
        events.append((on, 1, mido.Message('note_on', note=int(p), velocity=int(v), channel=channel)))
        events.append((off, 0, mido.Message('note_off', note=int(p), velocity=0, channel=channel)))
    events.sort(key=lambda e: (e[0], e[1]))          # note_offs before note_ons at the same tick
    now = 0
    for tick, _, msg in events:
        msg.time = tick - now
        now = tick
        tr.append(msg)
    tr.append(mido.MetaMessage('end_of_track', time=0))
    return tr


def _tempo_track(bpm, name):
    tr = mido.MidiTrack()
    tr.append(mido.MetaMessage('track_name', name=name, time=0))
    tr.append(mido.MetaMessage('set_tempo', tempo=mido.bpm2tempo(bpm), time=0))
    tr.append(mido.MetaMessage('time_signature', numerator=4, denominator=4, time=0))
    tr.append(mido.MetaMessage('end_of_track', time=0))
    return tr


def chord_notes(chords, vel=100):
    return [(p, c.start, c.length, vel) for c in chords for p in c.voicing]


def write_parts(path, bpm, parts, title='SK Generator'):
    """parts: list of (track_name, notes). One multi-track type-1 file."""
    mf = mido.MidiFile(type=1, ticks_per_beat=PPQ)
    mf.tracks.append(_tempo_track(bpm, title))
    for i, (name, notes) in enumerate(parts):
        mf.tracks.append(_track(name, notes, channel=i))
    mf.save(path)


def write_single(path, bpm, name, notes):
    mf = mido.MidiFile(type=1, ticks_per_beat=PPQ)
    mf.tracks.append(_tempo_track(bpm, name))
    mf.tracks.append(_track(name, notes))
    mf.save(path)

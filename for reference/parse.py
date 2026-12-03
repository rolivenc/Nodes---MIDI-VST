"""Parse a folder of MIDI files into a normalized JSON note dump + per-file stats."""
import sys, os, json, glob
import mido

SRC = sys.argv[1]
OUT = sys.argv[2]

def parse(path):
    mf = mido.MidiFile(path)
    ppq = mf.ticks_per_beat or 96
    tempo = None
    notes = []
    track_names = []
    for ti, tr in enumerate(mf.tracks):
        t = 0
        on = {}
        name = None
        for msg in tr:
            t += msg.time
            if msg.type == 'track_name':
                name = msg.name
            elif msg.type == 'set_tempo' and tempo is None:
                tempo = mido.tempo2bpm(msg.tempo)
            elif msg.type == 'note_on' and msg.velocity > 0:
                on.setdefault((msg.channel, msg.note), []).append((t, msg.velocity))
            elif msg.type in ('note_off', 'note_on'):
                k = (msg.channel, msg.note)
                if on.get(k):
                    st, vel = on[k].pop(0)
                    if t > st:
                        notes.append(dict(p=msg.note, s=st/ppq, d=(t-st)/ppq, v=vel, tr=ti, ch=msg.channel))
        track_names.append(name)
    notes.sort(key=lambda n: (n['s'], n['p']))
    # drop drum channel
    notes = [n for n in notes if n['ch'] != 9]
    return dict(file=os.path.basename(path), ppq=ppq, bpm=round(tempo, 2) if tempo else None,
                tracks=[t for t in track_names if t], notes=notes)

res = []
for f in sorted(glob.glob(os.path.join(SRC, '*.mid'))):
    try:
        res.append(parse(f))
    except Exception as e:
        res.append(dict(file=os.path.basename(f), error=str(e), notes=[]))
json.dump(res, open(OUT, 'w'))
print(len(res), 'files;', sum(1 for r in res if r.get('error')), 'errors')
for r in res:
    if r.get('error'): print('ERR', r['file'], r['error'])

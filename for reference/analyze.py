"""Harmonic / rhythmic / voicing analysis of Rafael's reference MIDI -> profile JSON + report data."""
import json, sys, math, re
from collections import Counter, defaultdict

NOTES = sys.argv[1] if len(sys.argv) > 1 else 'notes.json'
OUTF = sys.argv[2] if len(sys.argv) > 2 else 'analysis.json'
d = json.load(open(NOTES))

EXCLUDE = {
    'moonlight1.mid', 'moonlight2.mid', 'moonlight3.mid', 'Pirates_of_the_Carribbean_Medley_.mid',
    'MIDI Cymatics - Lovecraft - 124 BPM G Min.mid', 'default1.mid', 'default2.mid', 'default3.mid',
    'Closed_Hat_01.mid', 'Midi_Arp_06_F#.mid',
}
NAMES = ['C', 'C#', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B']

# ---------- key detection (Krumhansl-Kessler, duration weighted)
MAJ = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88]
MIN = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17]
def corr(a, b):
    ma, mb = sum(a)/12, sum(b)/12
    num = sum((x-ma)*(y-mb) for x, y in zip(a, b))
    den = math.sqrt(sum((x-ma)**2 for x in a)*sum((y-mb)**2 for y in b))
    return num/den if den else 0
def detect_key(notes):
    h = [0]*12
    for n in notes: h[n['p'] % 12] += n['d']
    best = None
    for t in range(12):
        for mode, prof in (('maj', MAJ), ('min', MIN)):
            r = corr(h, prof[-t:]+prof[:-t] if t else prof)
            if best is None or r > best[0]: best = (r, t, mode)
    return best  # (score, tonic pc, mode)

# ---------- chord templates (intervals from root)
TEMPL = {
    '': {0, 4, 7}, 'm': {0, 3, 7}, 'dim': {0, 3, 6}, 'sus2': {0, 2, 7}, 'sus4': {0, 5, 7}, '5': {0, 7},
    '7': {0, 4, 7, 10}, 'maj7': {0, 4, 7, 11}, 'm7': {0, 3, 7, 10}, 'add9': {0, 2, 4, 7}, 'madd9': {0, 2, 3, 7},
    'maj9': {0, 2, 4, 7, 11}, 'm9': {0, 2, 3, 7, 10}, '6': {0, 4, 7, 9}, 'm6': {0, 3, 7, 9}, 'aug': {0, 4, 8},
    'm7b5': {0, 3, 6, 10}, '7sus4': {0, 5, 7, 10},
}
PRIOR = {'': .3, 'm': .3, '5': -.4, 'dim': -.2, 'aug': -.4, 'm7b5': -.3, '7sus4': -.1}
def name_chord(pcs, bass_pc):
    pcs = set(pcs)
    best = None
    for r in range(12):
        rel = {(p-r) % 12 for p in pcs}
        for q, t in TEMPL.items():
            hit = len(rel & t); miss = len(t - rel); extra = len(rel - t)
            s = hit*1.0 - miss*1.2 - extra*0.9 + PRIOR.get(q, 0) + (0.35 if r == bass_pc else 0)
            if best is None or s > best[0]: best = (s, r, q)
    return best[1], best[2]

MINOR_DEG = {0: 'i', 1: 'bII', 2: 'ii', 3: 'III', 4: 'III#', 5: 'iv', 6: '#iv', 7: 'v', 8: 'VI', 9: 'vi#', 10: 'VII', 11: 'vii#'}
MAJOR_DEG = {0: 'I', 1: 'bII', 2: 'ii', 3: 'bIII', 4: 'iii', 5: 'IV', 6: '#iv', 7: 'V', 8: 'bVI', 9: 'vi', 10: 'bVII', 11: 'vii'}
def roman(root, q, tonic, mode):
    iv = (root - tonic) % 12
    base = (MINOR_DEG if mode == 'min' else MAJOR_DEG)[iv]
    minorish = q.startswith('m') and not q.startswith('maj') or q in ('dim', 'm7b5')
    letters = base.lstrip('b#'); acc = base[:len(base)-len(letters)]
    letters = letters.rstrip('#')
    letters = letters.lower() if minorish else letters.upper()
    suf = {'dim': '°', 'm7b5': 'ø'}.get(q, '' if q in ('', 'm') else q.lstrip('m') if q.startswith('m') and not q.startswith('maj') else q)
    return acc + letters + suf

NEUTRAL = {'5', 'sus2', 'sus4', '7sus4'}
DIATONIC_MIN = {0: 'i', 2: 'ii', 3: 'III', 5: 'iv', 7: 'v', 8: 'VI', 10: 'VII', 1: 'bII'}
def degree_only(root, tonic, mode, q):
    if q in NEUTRAL and mode == 'min' and (root - tonic) % 12 in DIATONIC_MIN:
        return DIATONIC_MIN[(root - tonic) % 12]
    r = roman(root, q, tonic, mode)
    # strip extension suffix for transition stats: keep numeral + quality case
    out = ''
    for ch in r:
        if ch in 'bIViv#' : out += ch
        else: break
    return out or r

# ---------- segmentation into chords
def segment(notes, min_len=0.5):
    """Slice by onsets; pitch content = notes sounding. Merge identical consecutive."""
    pts = sorted(set([round(n['s'], 3) for n in notes] + [round(n['s']+n['d'], 3) for n in notes]))
    segs = []
    for a, b in zip(pts, pts[1:]):
        if b - a < 1e-3: continue
        sounding = [n for n in notes if n['s'] <= a+1e-3 and n['s']+n['d'] >= b-1e-3]
        if len(sounding) < 2: continue
        segs.append([a, b, sounding])
    merged = []
    for s in segs:
        pcs = frozenset(n['p'] % 12 for n in s[2])
        if merged and merged[-1][3] == pcs and abs(merged[-1][1]-s[0]) < 1e-3:
            merged[-1][1] = s[1]
        else:
            merged.append([s[0], s[1], s[2], pcs])
    return [m for m in merged if m[1]-m[0] >= min_len]

def bar_harmony(notes, beats_per=4):
    """For arps / melodies: implied chord per bar (or half bar) via duration-weighted pcs."""
    end = max(n['s']+n['d'] for n in notes)
    out = []
    t = 0
    while t < end - 0.01:
        h = Counter()
        bass = None; lo = 999
        for n in notes:
            ov = min(n['s']+n['d'], t+beats_per) - max(n['s'], t)
            if ov > 0:
                h[n['p'] % 12] += ov
                if n['p'] < lo: lo, bass = n['p'], n['p'] % 12
        if h:
            tot = sum(h.values())
            pcs = [p for p, w in h.items() if w/tot > 0.08]
            out.append((t, pcs, bass))
        t += beats_per
    return out

# ---------- per file
files = [r for r in d if r['file'] not in EXCLUDE and r['notes']]
report = []
trans = Counter(); chord_counter = Counter(); qual_counter = Counter(); prog_strings = Counter()
key_counter = Counter(); mode_counter = Counter(); first_chord = Counter()
voicing = defaultdict(list); topmoves = []; commontones = []; chord_len = []
arp_rates = Counter(); arp_patterns = Counter(); arp_oct_span = []
mel_intervals = Counter(); mel_strong_ct = []; mel_durs = Counter(); mel_onsets = Counter(); mel_contour = Counter()
vel_flat = 0; vel_total = 0
bpms = Counter(); deg_q = defaultdict(Counter)

def kind_of(r):
    n = r['notes']
    ons = sorted(set(round(x['s'], 3) for x in n))
    poly = sum(sum(1 for x in n if x['s'] <= o+1e-3 and x['s']+x['d'] > o+1e-3) for o in ons)/len(ons)
    fn = r['file'].lower()
    if 'arp' in fn and poly < 1.6: return 'arp', poly
    if poly < 1.3: return 'arp' if len(n) > 24 else 'melody', poly
    if poly >= 2.8: return 'chords', poly
    return 'mixed', poly

for r in files:
    n = r['notes']
    if len(n) > 1500: continue  # untitled.mid full song handled separately
    kind, poly = kind_of(r)
    ks, tonic, mode = detect_key(n)
    m = re.search(r'_([A-G])(#|b)?(min)?\.mid$', r['file']) or re.search(r'[ _]([A-G])(#|b)?\s?(min|Min|m)(?=[ _.])', r['file'])
    hint = None
    if m:
        pc = NAMES.index({'C#':'C#','D#':'Eb','F#':'F#','G#':'Ab','A#':'Bb'}.get(m.group(1)+(m.group(2) or ''), m.group(1)+(m.group(2) or '')))
        hint = pc
    rel_min = (tonic + 9) % 12 if mode == 'maj' else tonic
    if hint is not None:
        w0 = Counter()
        for x in n: w0[x['p'] % 12] += x['d']
        if hint in [p for p, _ in w0.most_common(5)]:
            tonic, mode = hint, 'min' if m.group(3) or hint == rel_min else mode
    elif mode == 'maj':
        w = Counter()
        for x in n: w[x['p'] % 12] += x['d']
        # minor tonic triad weight vs major tonic triad weight
        mt = w[rel_min] + w[(rel_min+3)%12] + w[(rel_min+7)%12]
        Mt = w[tonic] + w[(tonic+4)%12] + w[(tonic+7)%12]
        if mt >= Mt * 0.95: tonic, mode = rel_min, 'min'
    key_counter[(NAMES[tonic], mode)] += 1; mode_counter[mode] += 1
    if r['bpm'] and r['bpm'] < 300: bpms[round(r['bpm'])] += 1
    vels = [x['v'] for x in n]; vel_total += 1
    if max(vels)-min(vels) <= 2: vel_flat += 1
    entry = dict(file=r['file'], kind=kind, poly=round(poly, 1), key=f"{NAMES[tonic]} {'minor' if mode=='min' else 'major'}",
                 keyconf=round(ks, 2), bpm=r['bpm'] if r['bpm'] and r['bpm'] < 300 else None)

    chords = []
    if kind in ('chords', 'mixed'):
        for a, b, sounding, pcs in segment(n, 0.75 if kind == 'chords' else 1.0):
            low = min(x['p'] for x in sounding)
            root, q = name_chord(pcs, low % 12)
            chords.append(dict(t=a, len=b-a, root=root, q=q, ps=sorted(x['p'] for x in sounding)))
    if kind in ('chords', 'mixed') and len(chords) < 2:
        for t, pcs, bass in bar_harmony(n, 2):
            if len(pcs) >= 2:
                root, q = name_chord(pcs, bass)
                chords.append(dict(t=t, len=2, root=root, q=q, ps=None))
    elif kind not in ('chords', 'mixed'):
        for t, pcs, bass in bar_harmony(n, 4):
            if len(pcs) >= 2:
                root, q = name_chord(pcs, bass)
                chords.append(dict(t=t, len=4, root=root, q=q, ps=None))
    # collapse repeats
    col = []
    for c in chords:
        if col and col[-1]['root'] == c['root'] and col[-1]['q'] == c['q']:
            col[-1]['len'] += c['len']
        else:
            col.append(dict(c))
    rn = [roman(c['root'], c['q'], tonic, mode) for c in col]
    entry['chords'] = [f"{NAMES[c['root']]}{c['q']}" for c in col][:16]
    entry['roman'] = rn[:16]
    # stats only for minor-key files (the target domain) — major files normalised as relative minor
    t2, m2 = tonic, mode
    if mode == 'maj':  # express relative to relative minor so stats share a frame
        t2, m2 = (tonic + 9) % 12, 'min'
    degs = [degree_only(c['root'], t2, m2, c['q']) for c in col]
    for c in col:
        deg_q[degree_only(c['root'], t2, m2, c['q'])][c['q'] or 'maj'] += 1
        qual_counter[c['q'] or 'maj'] += 1
        chord_counter[degree_only(c['root'], t2, m2, c['q'])] += 1
        chord_len.append(c['len'])
    if degs: first_chord[degs[0]] += 1
    for a, b in zip(degs, degs[1:]): trans[(a, b)] += 1
    if 3 <= len(degs) <= 8: prog_strings[' – '.join(degs[:4])] += 1

    if kind == 'chords':
        prev = None
        for c in col:
            ps = c['ps']
            if not ps: continue
            voicing['size'].append(len(ps)); voicing['span'].append(ps[-1]-ps[0]); voicing['low'].append(ps[0]); voicing['top'].append(ps[-1])
            if len(ps) > 1: voicing['bassgap'].append(ps[1]-ps[0])
            # bass doubled at octave?
            voicing['oct_bass'].append(1 if (ps[0]+12) in ps else 0)
            if prev:
                topmoves.append(ps[-1]-prev[-1])
                commontones.append(len({p % 12 for p in ps} & {p % 12 for p in prev}))
            prev = ps

    if kind == 'arp':
        ons = [x['s'] for x in n]
        steps = Counter(round(b-a, 3) for a, b in zip(ons, ons[1:]) if b > a)
        step = steps.most_common(1)[0][0] if steps else 0
        label = {0.25: '1/16', 0.5: '1/8', 0.333: '1/8T', 0.167: '1/16T', 0.125: '1/32', 1.0: '1/4', 0.75: 'dotted 1/8'}.get(step, str(step))
        arp_rates[label] += 1; entry['arp_rate'] = label
        # contour pattern per 4-note group (up/down)
        ps = [x['p'] for x in n]
        dirs = ''.join('U' if b > a else 'D' if b < a else '=' for a, b in zip(ps, ps[1:]))
        for i in range(0, len(dirs)-3, 4): arp_patterns[dirs[i:i+3]] += 1
        arp_oct_span.append((max(ps)-min(ps))/12)
        gates = [x['d']/step for x in n if step]
        entry['arp_gate'] = round(sum(gates)/len(gates), 2) if gates else None

    if kind in ('melody', 'mixed', 'arp') or len(r['tracks']) > 1:
        # skyline melody: top note per onset
        by = defaultdict(list)
        for x in n: by[round(x['s'], 3)].append(x)
        sky = [max(v, key=lambda x: x['p']) for k, v in sorted(by.items())]
        if kind != 'arp':
            for a, b in zip(sky, sky[1:]):
                mel_intervals[b['p']-a['p']] += 1
            for x in sky:
                mel_durs[round(x['d'], 2)] += 1
                mel_onsets[round(x['s'] % 1, 3)] += 1
            # chord-tone ratio on downbeats vs implied harmony per bar
            bh = {t: set(pcs) for t, pcs, _ in bar_harmony(n, 4)}
            for x in sky:
                if abs(x['s'] % 1) < 0.01 and (x['s'] % 2) < 0.01:
                    bar = (x['s']//4)*4
                    if bar in bh:
                        rt, q = name_chord(bh[bar], None)
                        tones = {(rt+i) % 12 for i in TEMPL[q]}
                        mel_strong_ct.append(1 if x['p'] % 12 in tones else 0)
    report.append(entry)

def pct(c, k): return round(100*c[k]/sum(c.values()), 1) if sum(c.values()) else 0
def mean(xs): return round(sum(xs)/len(xs), 2) if xs else None

summary = dict(
    files_used=len(report), excluded=sorted(EXCLUDE) + ['untitled.mid (full arrangement, analysed separately)'],
    kinds=Counter(e['kind'] for e in report),
    keys=[(f"{k[0]} {k[1]}", v) for k, v in key_counter.most_common()],
    modes=dict(mode_counter), bpms=bpms.most_common(),
    chord_degree_freq=[(k, v, pct(chord_counter, k)) for k, v in chord_counter.most_common()],
    first_chord=first_chord.most_common(),
    qualities=[(k, v, pct(qual_counter, k)) for k, v in qual_counter.most_common()],
    transitions=[(f"{a} → {b}", v) for (a, b), v in trans.most_common(40)],
    progressions=prog_strings.most_common(25),
    chord_len_beats=Counter(round(x) for x in chord_len).most_common(8),
    voicing=dict(size=mean(voicing['size']), span=mean(voicing['span']), lowest_avg=mean(voicing['low']),
                 top_avg=mean(voicing['top']), bass_gap=mean(voicing['bassgap']), oct_doubled_bass=mean(voicing['oct_bass']),
                 size_dist=Counter(voicing['size']).most_common(), span_dist=Counter(min(s//6*6, 36) for s in voicing['span']).most_common()),
    top_note_motion=Counter(abs(m) for m in topmoves).most_common(10), avg_common_tones=mean(commontones),
    arp_rates=arp_rates.most_common(), arp_contours=arp_patterns.most_common(8), arp_octave_span=mean(arp_oct_span),
    mel_intervals=mel_intervals.most_common(15), mel_strong_beat_chord_tone=mean(mel_strong_ct),
    mel_durations=mel_durs.most_common(10), mel_onset_in_beat=mel_onsets.most_common(10),
    degree_qualities={k: v.most_common(6) for k, v in deg_q.items() if sum(v.values()) >= 5},
    velocity_flat_files=f"{vel_flat}/{vel_total}",
)
json.dump(dict(summary=summary, files=report), open(OUTF, 'w'), indent=1, default=str)
print(json.dumps(summary, indent=1, default=str))

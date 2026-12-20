"""Builds app/src/main/assets/Samples from CC0 libraries. Nothing is fetched at run time by the app.
usage: python -I fetch_sounds.py <folder with numpy, scipy, soundfile> <file lists folder> <download cache> <assets folder>"""
import concurrent.futures as cf, hashlib, io, json, os, re, struct, sys, urllib.parse, urllib.request
sys.path.insert(0, sys.argv[1])
import numpy as np, soundfile as sf
from scipy import signal
TREES, CACHE, OUT = sys.argv[2:5]
R808, TR8, VCSL, VSCO, VIRT, FPAT = ('tidalcycles/sounds-tr808-fischer', 'MckAudio/MckSamplePacks', 'sgossner/VCSL',
    'sgossner/VSCO-2-CE', 'sfzinstruments/virtuosity_drums', 'freepats/synthesizer-percussion')
ID, MB, CC, AE = 'Idiophones/', 'Membranophones/Struck Membranophones/', 'Chordophones/', 'Aerophones/'
S = ID + 'Struck Idiophones/'
# folder, name, repo, path regex, longest length in seconds
DRUMS = []
def d(folder, repo, items):
    for n, rx, sec in items: DRUMS.append((folder, n, repo, rx, sec))
d('808', R808, [('KICK', r'bd8/BD5025\.', 1), ('KICK LONG', r'bd8/BD5075\.', 2), ('KICK SHORT', r'bd8/BD5000\.', 1), ('SNARE', r'sd8/SD5025\.', 1), ('SNARE BRIGHT', r'sd8/SD7550\.', 1),
    ('CLAP', r'cp8/CP\.', 1), ('RIM', r'rs8/RS\.', 1), ('HAT', r'ch8/CH\.', 1), ('OPENHAT', r'oh8/OH25\.', 1), ('CYMBAL', r'cy8/CY5025\.', 2.5), ('COWBELL', r'cb8/CB\.', 1), ('CLAVE', r'cl8/CL\.', 1),
    ('MARACAS', r'ma8/MA\.', 1), ('TOM LOW', r'lt8/LT50\.', 1), ('TOM MID', r'mt8/MT50\.', 1), ('TOM HIGH', r'ht8/HT50\.', 1), ('CONGA LOW', r'lc8/LC50\.', 1), ('CONGA HIGH', r'hc8/HC50\.', 1)])
d('909', TR8, [('KICK', r'TR8/BD/004', 1), ('KICK HARD', r'TR8/BD/012', 1), ('SNARE', r'TR8/SD/005', 1), ('SNARE HARD', r'TR8/SD/011', 1), ('CLAP', r'TR8/PERC/019', 1), ('RIM', r'TR8/PERC/009', 1), ('HAT', r'TR8/HATS/008', 1),
    ('OPENHAT', r'TR8/HATS/007', 1), ('CRASH', r'TR8/HATS/020', 2.5), ('RIDE', r'TR8/HATS/026', 2), ('TOM LOW', r'TR8/TOMS/010', 1), ('TOM MID', r'TR8/TOMS/011', 1), ('TOM HIGH', r'TR8/TOMS/012', 1)])
d('707', TR8, [('KICK', r'TR8/BD/009', 1), ('SNARE', r'TR8/SD/008', 1), ('CLAP', r'TR8/PERC/021', 1), ('RIM', r'TR8/PERC/012', 1), ('HAT', r'TR8/HATS/012', 1), ('OPENHAT', r'TR8/HATS/011', 1), ('CRASH', r'TR8/HATS/022', 2), ('RIDE', r'TR8/HATS/028', 2), ('TAMBOURINE', r'TR8/PERC/036', 1)])
d('606', TR8, [('KICK', r'TR8/BD/015', 1), ('SNARE', r'TR8/SD/013', 1), ('HAT', r'TR8/HATS/014', 1), ('OPENHAT', r'TR8/HATS/013', 1), ('CYMBAL', r'TR8/HATS/024', 2)])
d('LATIN', TR8, [('CONGA LOW', r'TR8/PERC/001', 1), ('CONGA HIGH', r'TR8/PERC/002', 1), ('CONGA MUTE', r'TR8/PERC/003', 1), ('TIMBALE LOW', r'TR8/PERC/004', 1), ('TIMBALE HIGH', r'TR8/PERC/005', 1), ('BONGO LOW', r'TR8/PERC/006', 1), ('BONGO HIGH', r'TR8/PERC/007', 1),
    ('AGOGO LOW', r'TR8/PERC/014', 1), ('AGOGO HIGH', r'TR8/PERC/016', 1), ('CABASA', r'TR8/PERC/028', 1), ('WHISTLE', r'TR8/PERC/029', 1), ('QUIJADA', r'TR8/PERC/031', 1), ('STARCHIME', r'TR8/PERC/035', 2)])
v = r'Samples/mid/%s'
d('ACOUSTIC', VIRT, [('KICK', v % r'kick/mid_kick_snon_vl4_rr1\.', 1), ('KICK SOFT', v % r'kick/mid_kick_snon_vl2_rr1\.', 1), ('SNARE', v % r'snare/mid_snare_center_vl28\.', 1), ('SNARE SOFT', v % r'snare/mid_snare_center_vl10\.', 1), ('RIMSHOT', v % r'snare/mid_snare_rimshot_vl9\.', 1),
    ('CROSSSTICK', v % r'snare/mid_snare_crossstick_vl12\.', 1), ('SNARE FLAM', v % r'snare/mid_snare_flam_vl9\.', 1), ('HAT', v % r'hh/mid_hh_closed_vl3_rr1\.', 1), ('HAT HALF', v % r'hh/mid_hh_half_vl3_rr1\.', 1), ('OPENHAT', v % r'hh/mid_hh_open_vl3_rr1\.', 2), ('HAT PEDAL', v % r'hh/mid_hh_pedal_vl3_rr1\.', 1),
    ('TOM LOW', v % r'ltom/mid_ltom_center_vl12\.', 1.5), ('TOM HIGH', v % r'htom/mid_htom_center_vl12\.', 1.5), ('CRASH', v % r'crash/mid_crash_crash_vl3_rr1\.', 3), ('RIDE', v % r'ride/mid_ride_ride_vl3_rr1\.', 2.5), ('RIDE BELL', v % r'ride/mid_ride_bell_vl3_rr1\.', 2.5)])
d('ANALOG', FPAT, [('KICK A', r'Kick04', 1), ('KICK B', r'Kick06', 1), ('SNARE A', r'Snare09', 1), ('SNARE B', r'Snare14', 1), ('CLAP', r'Clap01', 1), ('CLAVE', r'Claves01', 1), ('HAT A', r'ClosedHiHat01', 1), ('HAT B', r'ClosedHiHat02', 1), ('OPENHAT', r'OpenHiHat02', 1), ('CYMBAL', r'Cymbal02', 2),
    ('SHAKER', r'Shaker04', 1), ('TOM LOW', r'LowTom02-01', 1), ('TOM MID', r'MidTom02-01', 1), ('TOM HIGH', r'HighTom02-01', 1)])
d('PERCUSSION', VCSL, [('CONGA', MB + r'Conga/Conga_HitN_v2_rr1', 1), ('TUMBA', MB + r'Conga/Tumba_HitN_v2_rr1', 1), ('QUINTO', MB + r'Conga/Quinto_HitN_v2_rr1', 1), ('BONGO HIGH', MB + r'Bongos/BongoH_Hit1_v2_rr1', 1), ('BONGO LOW', MB + r'Bongos/BongoL_Hit1_v2_rr1', 1),
    ('DARBUKA DUM', MB + r'Darbuka/Darbuka_1_hit_vl2_rr1', 1), ('DARBUKA TEK', MB + r'Darbuka/Darbuka_3_hit_vl2_rr1', 1), ('FRAME DRUM', MB + r'Frame Drum/HDrumL_Hit_v3_rr1', 1.5), ('CAJON BASS', S + r'Cajon/Cajon_hit1_f_rr1', 1), ('CAJON SLAP', S + r'Cajon/Cajon_hit3_f_rr1', 1), ('CLAPS', S + r'Claps/Clap_rr1', 1), ('CLAP SOLO', S + r'Claps/SoloClap_vl3', 1),
    ('SHAKER', S + r'Shaker, Small/Mid_ShakerDouble_Down_rr1', 1), ('SHAKER BIG', S + r'Shaker, Large/LShaker_Hit_rr1', 1), ('CABASA', S + r'Cabasa/Cabasa1_Hit_rr1', 1), ('TAMBOURINE', S + r'Tambourine 1/Tamb1_Hit_v2_rr1', 1), ('COWBELL', S + r'Cowbells/Cowbell1_Hit_v3_rr1', 1), ('CLAVE', S + r'Claves/Claves1_Hit_v2_rr1', 1),
    ('WOODBLOCK', S + r'Woodblock/wood_click_f_rr1', 1), ('AGOGO HIGH', S + r'Agogo Bells/Agogo_High_v2_rr1', 1), ('AGOGO LOW', S + r'Agogo Bells/Agogo_Low_v2_rr1', 1), ('GUIRO', S + r'Guiro/Guiro_Fast_rr1', 1), ('TRIANGLE', S + r'Triangles/Triangle1_Hit_v2_rr1', 2), ('VIBRASLAP', S + r'Vibraslap/', 2),
    ('FINGER CYMBAL', S + r'Finger Cymbals/', 2), ('GONG', S + r'Gong 1/gong_f\.', 4), ('ANVIL', S + r'Anvil/Anvil_Hit1_v3', 1.5), ('BRAKE DRUM', S + r'Brake Drum/BrakeDrum1_Hammer_v2', 1.5), ('SLAPSTICK', S + r'Slapstick/', 1), ('TIMPANI', MB + r'Timpani 1/Hit/Timpani2_Hit_v4_rr1', 3)])
# folder, name, repo, regex, seconds, note in the library's file name (only the note letter matters, the octave is measured)
MEL = [('KEYS', 'PIANO', VCSL, CC + r'Zithers/Upright Piano, Knight/.*Sustains/Player_vl2_rr1_C#3\.', 4, 'C#'), ('KEYS', 'PIANO SOFT', VCSL, CC + r'Zithers/Upright Piano, Knight/.*Sustains/Player_vl1_rr1_C#3\.', 4, 'C#'), ('KEYS', 'FM PIANO', VCSL, r'Electrophones/TX81Z/FM Piano/FMPiano_C4_vl2', 4, 'C'),
    ('KEYS', 'ORGAN', VCSL, AE + r'Edge-blown Aerophones/Pipe Organ/Loud/Rode_Man3Open_C4', 4, 'C'), ('KEYS', 'ORGAN SOFT', VCSL, AE + r'Edge-blown Aerophones/Pipe Organ/Quiet/NT5_Man3Quiet_C4', 4, 'C'),
    ('MALLETS', 'VIBES', VCSL, S + r'Vibraphone/Soft Mallets/Vibes_soft_C3_v2', 4, 'C'), ('MALLETS', 'VIBES BOWED', VCSL, S + r'Vibraphone/Bowed/Vibes_bowed_D4', 4, 'D'), ('MALLETS', 'MARIMBA', VCSL, S + r'Marimba/Marimba_hit_Outrigger_C4_med', 2, 'C'), ('MALLETS', 'GLOCK', VCSL, S + r'Glockenspiel/glock_medium_C5', 3, 'C'),
    ('MALLETS', 'KALIMBA', VCSL, ID + r'Plucked Idiophones/Kalimba, Kenya/Mbira6_Normal_MainSpirit_B3_k3', 3, 'B'), ('MALLETS', 'TUBULAR BELL', VCSL, S + r'Tubular Bells 1/chimes_C4_ff', 5, None), ('MALLETS', 'WINE GLASS', VCSL, ID + r'Friction Idiophones/Wine Glasses/Sustains/Fast/glass4_D5_Fast_1_Main', 5, 'D'),
    ('STRINGS', 'HARP', VCSL, CC + r'Composite Chordophones/Concert Harp/KSHarp_C3_mf3', 4, 'C'), ('STRINGS', 'VIOLINS', VSCO, r'Strings/Violin Section/susVib/VlnEns_susVib_C4_v2', 5, 'C'), ('STRINGS', 'VIOLINS PIZZ', VSCO, r'Strings/Violin Section/Pizz/VlnEns_Pizz_C4_v2_rr1', 2, 'C'), ('STRINGS', 'VIOLINS SHORT', VSCO, r'Strings/Violin Section/Spic/VlnEns_Spic_C4_v2_rr1', 2, 'C'),
    ('STRINGS', 'CELLOS', VSCO, r'Strings/Cello Section/susvib/susvib_C3_v1_1', 5, 'C'), ('STRINGS', 'CELLOS PIZZ', VSCO, r'Strings/Cello Section/pizzT/pizzT_C3_v2_RR1', 2, 'C'), ('STRINGS', 'CELLOS SHORT', VSCO, r'Strings/Cello Section/spic/spic_C3_v2_RR1', 2, 'C'), ('STRINGS', 'TREMOLO', VSCO, r'Strings/Violin Section/Trem/VlnEns_Trem_C4_v2', 5, 'C'),
    ('STRINGS', 'UPRIGHT BASS', VSCO, r'Strings/Solo Contrabass/Pizz/.*C1_v3_rr1', 2.5, 'C'), ('WINDS', 'FLUTE', VSCO, r'Woodwinds/Flute/expvib/LDFlute_expvib_C4', 4, 'C'), ('WINDS', 'FLUTE SHORT', VSCO, r'Woodwinds/Flute/stac/LDFlute_stac_C4_v2_rr1', 1, 'C'), ('WINDS', 'TRUMPET', VSCO, r'Brass/Trumpet/susvib/Sum_SHTrumpet_susvib_C3_v2', 3, 'C'),
    ('WINDS', 'FRENCH HORN', VSCO, r'Brass/F Horn/sus/MOHorn_sus_C3_v3', 4, 'C'), ('WINDS', 'TENOR SAX', VCSL, AE + r'Reed Aerophones/Tenor Saxophone/Non-Vibrato/BrettTenor_NV_Main_C4_vl3', 4, 'C'), ('WINDS', 'TRAIN WHISTLE', VCSL, AE + r'Edge-blown Aerophones/Train Whistle, Toy/', 2, None)]
KITS = {'808': ['KICK', 'KICK LONG', 'SNARE', 'SNARE BRIGHT', 'CLAP', 'RIM', 'HAT', 'OPENHAT', 'CYMBAL', 'COWBELL', 'CLAVE', 'MARACAS', 'TOM LOW', 'TOM MID', 'TOM HIGH', 'CONGA HIGH'], '909': None, '707': None, '606': None, 'LATIN': None, 'ACOUSTIC': None, 'ANALOG': None, 'PERCUSSION': None}

trees = {}
def tree(repo):
    if repo not in trees:
        lst = f'{TREES}/{repo.replace("/", "_")}.txt'
        if not os.path.exists(lst):  # size and path of every file in the repository
            j = json.load(urllib.request.urlopen(f'https://api.github.com/repos/{repo}/git/trees/HEAD?recursive=1', timeout=90)); os.makedirs(TREES, exist_ok=True)
            open(lst, 'w', encoding='utf8').write(''.join(f'{q.get("size", 0)}\t{q["path"]}\n' for q in j['tree'] if q['type'] == 'blob'))
        trees[repo] = [l.rstrip('\n').split('\t')[1] for l in open(f'{TREES}/{repo.replace("/", "_")}.txt', encoding='utf8') if re.search(r'\.(wav|flac)$', l.strip(), re.I)]
    return trees[repo]
def find(repo, rx):
    m = sorted(p for p in tree(repo) if re.search(rx, p))
    return m[0] if m else None
def get(repo, path):
    f = f'{CACHE}/{hashlib.sha1((repo + path).encode()).hexdigest()}{os.path.splitext(path)[1].lower()}'
    if not os.path.exists(f):
        b = urllib.request.urlopen(f'https://raw.githubusercontent.com/{repo}/HEAD/{urllib.parse.quote(path)}', timeout=90).read()
        if b[:7] == b'version': raise RuntimeError('git lfs pointer')
        open(f + '.part', 'wb').write(b); os.replace(f + '.part', f)
    return f
def load(f):
    x, sr = sf.read(f, dtype='float64', always_2d=True)
    x = x.mean(axis=1) if x.shape[1] > 1 and abs(np.corrcoef(x[:, 0], x[:, 1])[0, 1]) > .2 else x[:, 0]
    return x - x.mean(), sr
def rate(x, r):  # r = new length / old length
    n = int(round(len(x) * r)); p = 4096; y = np.concatenate([np.zeros(p), x, np.zeros(p)])
    z = signal.resample(y, int(round(len(y) * r))); a = int(round(p * r)); return z[a:a + n]
def trim(x, sr, sec):
    pk = np.abs(x).max(); on = np.argmax(np.abs(x) > pk * .02); x = x[max(0, on - int(.001 * sr)):][:int(sec * sr)]
    e = np.sqrt(signal.lfilter([.002], [1, -.998], x * x)); k = np.nonzero(e > e.max() * .0025)[0]; return x[:k[-1] + 1] if len(k) else x
def finish(x, sr, fade):
    n = min(len(x), int(fade * sr)); x = x.copy(); x[-n:] *= np.cos(np.linspace(0, np.pi / 2, n)) ** 2; i = min(len(x), int(.0007 * sr)); x[:i] *= np.linspace(0, 1, i); return x / np.abs(x).max() * .92
def pitch(x, sr):  # normalised autocorrelation over the steady part
    a = int(.12 * sr); s = x[a:a + int(.5 * sr)]
    if len(s) < .15 * sr: s = x[int(.02 * sr):]
    s = s * np.hanning(len(s)); n = 1 << (2 * len(s)).bit_length(); F = np.fft.rfft(s, n); ac = np.fft.irfft(np.abs(F) ** 2, n)[:len(s)]
    w = np.hanning(len(s)); W = np.fft.rfft(w, n); ac /= np.maximum(np.fft.irfft(np.abs(W) ** 2, n)[:len(s)], 1e-3); ac /= ac[0]
    lo, hi = int(sr / 2200), min(int(sr / 35), len(s) // 2); pk = [i for i in range(lo, hi) if ac[i] > ac[i - 1] and ac[i] >= ac[i + 1]]
    top = max(ac[i] for i in pk); i = next(i for i in pk if ac[i] > .93 * top); y0, y1, y2 = ac[i - 1:i + 2]; return sr / (i + .5 * (y0 - y2) / (y0 - 2 * y1 + y2)), top
def write(path, x, cues=()):
    os.makedirs(os.path.dirname(path), exist_ok=True); p = (np.clip(x, -1, 1) * 32767).round().astype('<i2').tobytes()
    c = b''
    if cues: c = b'cue ' + struct.pack('<II', 4 + 24 * len(cues), len(cues)) + b''.join(struct.pack('<II4sIII', i + 1, q, b'data', 0, 0, q) for i, q in enumerate(cues))
    b = b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, 44100, 88200, 2, 16) + b'data' + struct.pack('<I', len(p)) + p + c; open(path, 'wb').write(b'RIFF' + struct.pack('<I', len(b)) + b)

os.makedirs(CACHE, exist_ok=True); jobs = [(r[2], r[3], find(r[2], r[3]), r) for r in DRUMS + MEL]; miss = [(j[3][0], j[3][1]) for j in jobs if not j[2]]
if miss: print('NO MATCH:', miss)
jobs = [j for j in jobs if j[2]]
with cf.ThreadPoolExecutor(8) as ex: files = list(ex.map(lambda j: get(j[0], j[2]), jobs))
done, credits, total = {}, {}, 0
for (repo, _, path, r), f in zip(jobs, files):
    x, sr = load(f); note = ''
    if len(r) == 6:
        x = trim(x, sr, r[4] * 1.6)
        if r[5]:
            hz, conf = pitch(x, sr); st = 12 * np.log2(hz / 261.6256); pc = {'C': 0, 'C#': 1, 'D': 2, 'B': 11}[r[5]]; off = (st - pc + 6) % 12 - 6  # cents away from the named note
            to = round(st / 12) * 12; ratio = 2 ** ((st - to) / 12); x = rate(x, ratio); hz2, _ = pitch(x, sr); octv = 4 + to // 12
            note = f' C{int(octv)}'; print(f'{r[1]:15s} named {r[5]} measured {hz:7.1f} Hz conf {conf:.2f} off {off * 100:+5.0f}c -> C{int(octv)} {hz2:7.1f} Hz' + ('  CHECK' if abs(off) > .6 or conf < .8 or abs(12 * np.log2(hz2 / (261.6256 * 2 ** (to / 12)))) > .08 else ''))
        x = x[:int(r[4] * sr)]; x = rate(x, 44100 / sr) if sr != 44100 else x; x = finish(x, 44100, .5 if r[4] >= 3 else .08)
    else:
        x = trim(x, sr, r[4]); x = rate(x, 44100 / sr) if sr != 44100 else x; x = finish(x, 44100, .04)
    p = f'{OUT}/Samples/{r[0]}/{r[1]}{note}.wav'; write(p, x); total += os.path.getsize(p); done[(r[0], r[1])] = x; credits.setdefault(repo, []).append(f'{r[0]}/{r[1]}{note}.wav\t{path}')
for k, names in KITS.items():
    names = names or [n for (fo, n) in done if fo == k][:32]; x, cues = [], []; n = 0
    for q in names:
        if (k, q) not in done: continue
        cues.append(n); y = done[(k, q)]; x.append(y); n += len(y)
    p = f'{OUT}/Samples/KITS/KIT {k}.wav'; write(p, np.concatenate(x), cues); total += os.path.getsize(p); print('kit', k, len(cues), 'slices', round(n / 44100, 1), 's')
with open(f'{OUT}/Samples/CREDITS.txt', 'w', encoding='utf8', newline='\n') as f:
    f.write('These sounds come from libraries published under CC0 1.0 (public domain dedication).\nhttps://creativecommons.org/publicdomain/zero/1.0/\nThey were trimmed, normalised and, for melodic sounds, retuned to C.\n')
    for repo, l in credits.items(): f.write(f'\nhttps://github.com/{repo}\n' + '\n'.join('  ' + q.replace('\t', '  <-  ') for q in l) + '\n')
print(len(done), 'sounds', round(total / 1e6, 1), 'MB')

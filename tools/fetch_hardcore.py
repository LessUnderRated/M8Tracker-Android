"""Builds the HARDCORE folder of app/src/main/assets/Samples from open sources (MIT and CC0), see CREDITS.txt there.
usage: python -I fetch_hardcore.py <pylib with soundfile> <work dir> <assets dir>"""
import concurrent.futures as cf, json, os, re, struct, sys, urllib.parse, urllib.request
sys.path.insert(0, sys.argv[1])
import numpy as np, soundfile as sf
from scipy import signal
WORK, OUT = sys.argv[2], sys.argv[3] + '/Samples'
RAVE = 'https://raw.githubusercontent.com/guillaumemonet/gabber-apckey25/HEAD/sounds/'
PS = 'https://archive.org/download/producer-space-cc0-sample-library/'
JP = 'https://opengameart.org/sites/default/files/japanesefemalealienrobotvocalsfxpack.wav'
SR = 44100


def get(url, name=None):
    f = f'{WORK}/dl/' + (name or re.sub(r'[^\w.]+', '_', urllib.parse.unquote(url.split('//')[1]))[-110:])
    if not os.path.exists(f):
        for tries in range(3):
            try: b = urllib.request.urlopen(url, timeout=120).read(); break
            except OSError:
                if tries == 2: raise
        open(f + '.part', 'wb').write(b); os.replace(f + '.part', f)
    return f


def rate(x, r):  # r = new length / old length
    p = 4096; y = np.concatenate([np.zeros((p, x.shape[1])), x, np.zeros((p, x.shape[1]))]); z = signal.resample(y, int(round(len(y) * r)), axis=0); a = int(round(p * r)); return z[a:a + int(round(len(x) * r))]


def load(f, stereo=False):
    x, sr = sf.read(f, dtype='float64', always_2d=True)
    if not stereo: x = x.mean(axis=1, keepdims=True)
    return x, sr


def trim(x, sr, lead=.015, tail=.004):
    m = np.abs(x).max(axis=1); pk = m.max(); a = max(0, int(np.argmax(m > pk * lead)) - int(.001 * sr)); e = np.sqrt(signal.lfilter([.002], [1, -.998], m * m)); k = np.nonzero(e > e.max() * tail)[0]; return x[a:k[-1] + 1]


def finish(x, sr, fade=.02, sec=None):
    if sr != SR: x = rate(x, SR / sr)
    if sec: x = x[:int(sec * SR)]
    x = x - x.mean(axis=0); n = min(len(x), int(fade * SR)); x = x.copy(); x[-n:] *= (np.cos(np.linspace(0, np.pi / 2, n)) ** 2)[:, None]; i = min(len(x), 30); x[:i] *= np.linspace(0, 1, i)[:, None]; return x / np.abs(x).max() * .92


def write(path, x, cues=()):
    os.makedirs(os.path.dirname(path), exist_ok=True); ch = x.shape[1]; p = (np.clip(x, -1, 1) * 32767).round().astype('<i2').tobytes(); c = b''
    if cues: c = b'cue ' + struct.pack('<II', 4 + 24 * len(cues), len(cues)) + b''.join(struct.pack('<II4sIII', i + 1, q, b'data', 0, 0, q) for i, q in enumerate(cues))
    b = b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, ch, SR, SR * 2 * ch, 2 * ch, 16) + b'data' + struct.pack('<I', len(p)) + p + c; open(path, 'wb').write(b'RIFF' + struct.pack('<I', len(b)) + b)


# folder: (bank, name there, name here)
R = {'KICKS': [('bank6', 'Rotterdam', ''), ('bank6', 'Early', 'EARLY RAVE'), ('bank6', 'Frenchcore', ''), ('bank6', 'Long doef', ''), ('bank8', 'Terror', ''), ('bank8', 'Mainstream', ''), ('bank8', 'Long tail', ''), ('bank9', "Kick '91", 'OLDSCHOOL 91'), ('bank9', 'Soft doef', ''), ('bank10', 'Punchy', ''), ('bank11', 'Uptempo F', 'UPTEMPO'),
                ('bank12', 'Hardstyle kick', 'HARDSTYLE'), ('bank12', 'Euphoric kick', 'EUPHORIC'), ('bank7', 'Kick C', 'GABBER C'), ('anthem-drums', 'Mainstream kick C', 'ANTHEM C'), ('anthem-drums', 'Mainstream kick F', 'ANTHEM F'), ('anthem-drums', 'Mainstream kick G', 'ANTHEM G'), ('anthem-drums', 'Uptempo punch', ''), ('early-hardcore', 'Hall kick', 'HALL'), ('early-hardcore', 'Rotterdam 95', ''), ('early-hardcore', 'Tight punch', ''), ('early-hardcore', 'Boom tail', '')],
     'DRUMS': [('bank6', 'Clap', ''), ('bank6', 'Dirty clap', ''), ('bank6', 'Snare', ''), ('bank6', 'Open hat', ''), ('bank6', 'Closed hat', 'HAT'), ('bank6', 'Ride', ''), ('bank6', 'Crash', ''), ('bank9', 'Break snare', ''), ('bank9', 'Tambourine', ''), ('bank10', 'Hard clap', ''), ('anthem-drums', 'Clap', 'ANTHEM CLAP'), ('anthem-drums', 'Snare', 'ANTHEM SNARE'), ('anthem-drums', 'Reverse crash', ''), ('early-hardcore', 'Hall clap', ''), ('early-hardcore', 'Rave snare', ''), ('early-hardcore', 'Clap + snare', 'CLAP SNARE'), ('early-hardcore', 'Offbeat hat', ''), ('early-hardcore', 'Hall crash', '')],
     'BASS': [('bank8', 'Bass C', 'HARD BASS C'), ('bank11', 'Kick C', 'KICK BASS C'), ('bank9', 'Sub boom', '')],
     'SYNTHS': [('bank6', 'Hoover C', ''), ('bank7', 'Rave C', 'RAVE STAB C'), ('bank6', 'Stab Cm', ''), ('bank9', 'Piano Cm', 'RAVE PIANO CM'), ('bank9', 'Piano Fm', 'RAVE PIANO FM'), ('bank9', 'Piano Db', 'RAVE PIANO DB'), ('bank9', 'Piano Eb', 'RAVE PIANO EB'), ('bank9', 'Piano Ab', 'RAVE PIANO AB'), ('bank9', 'Mentasm', ''), ('bank9', 'Belgian stab', ''), ('bank9', 'Vox stab', ''), ('bank9', 'Choir ahh', ''), ('bank9', 'Rave zap', ''), ('bank8', 'Orchestra hit', ''),
                ('anthem-leads', 'Supersaw C', ''), ('anthem-leads', 'Screech C', ''), ('anthem-drops', 'Pluck C', ''), ('bank11', 'Supersaw Fm', 'SUPERSAW CHORD FM'), ('bank11', 'Supersaw Db', 'SUPERSAW CHORD DB'), ('bank11', 'Supersaw Eb', 'SUPERSAW CHORD EB'), ('bank11', 'Supersaw Ab', 'SUPERSAW CHORD AB'), ('anthem-chords', 'Jump hit Cm', ''), ('anthem-chords', 'Strings C', ''), ('early-hardcore', 'Early hoover', ''), ('early-hardcore', 'Hoover dive', ''), ('early-hardcore', 'Hardcore stab', ''), ('early-hardcore', 'Alarm lead', '')],
     'FX': [('bank7', 'Riser', ''), ('bank7', 'Downlifter', ''), ('bank7', 'Laser', ''), ('bank7', 'Impact', ''), ('bank7', 'Long siren', ''), ('bank6', 'Siren', ''), ('bank6', 'Horn', ''), ('bank9', 'Air raid', ''), ('bank9', 'Whistle', ''), ('bank9', 'Scratch', ''), ('bank11', 'Uplifter', ''), ('bank11', 'Tape stop', ''), ('bank12', 'Air horn', ''), ('bank12', 'Pitch riser', ''), ('anthem-drums', 'Sub drop', ''), ('early-hardcore', 'Siren rise', ''), ('early-hardcore', 'Crowd shout', 'CROWD'), ('early-hardcore', 'Noise blast', '')],
     'LOOPS': [('anthem-hooks', 'Happy hardcore hook', ''), ('anthem-hooks', 'Bouncy offbeat hook', ''), ('anthem-hooks', 'UK hardcore anthem', ''), ('anthem-hooks', 'Euphoric anthem hook', ''), ('anthem-hooks', 'Uptempo rising hook', ''), ('lead-riffs', 'Hardcore supersaw riff', 'SUPERSAW RIFF'), ('bank6', 'Hoover riff', ''), ('bank9', 'Piano riff', ''), ('bank9', 'Rave arp', ''), ('bank9', 'Break + kick', 'BREAK KICK'), ('bank9', 'Chopped break', ''), ('bank11', 'Pluck melody', ''), ('bank13', 'Piano chords', ''), ('anthem-drops', 'Pluck arp euphoric', 'PLUCK ARP'),
               ('anthem-drops', 'Offbeat bass euphoric', 'OFFBEAT BASS'), ('anthem-chords', 'Jump stabs euphoric', 'JUMP STABS'), ('anthem-drums', 'Snare build', ''), ('anthem-drums', 'Kick roll build', 'KICK BUILD'), ('early-hardcore', 'Hall beat 170', 'HALL BEAT'), ('early-hardcore', 'Roll beat 190', 'ROLL BEAT')]}
STEREO = {'SYNTHS', 'LOOPS'}
SH = ['Come On 1', 'Come On 3', 'Drop The Beat 1', 'Bring The Beat In', 'Everybody 1', 'Everybody 3', 'Go 1', 'Go 3', 'Ha 1', 'Here We Go 1', 'Here We Go 3', 'Hey 1', 'Hey 2', 'Hey 3', 'Ho 1', 'Ho 3', 'Hit It 1', 'Lets Go 1', 'Lets Go 2', 'Lets Go 4', 'Louder 1', 'Louder 3', 'Move 1', 'Oh 1', 'Oh 3', 'One 1', 'Two 1', 'Three 1', 'Four 1', 'Fire 1', 'Bass 1', 'Bass 4', 'Break it Down 1', 'Rock It 1', 'Stop 1', 'Turn it Up 1', 'Turn it Up 4', 'What 1', 'Yeah 1', 'Yeah 2', 'Yo 1', 'Uh 1', 'Do it Again 1', 'Alright 1', 'Check It Out 1']
SH2 = ['Are You Ready for This 1', 'Are You Ready for This 3', 'Bring it Back Now 1', 'Here Comes the Drop 1', 'Here Comes the Drop 3', 'Im Gonna Explode', 'Ive Got the Need for Speed 1', 'Rewind', 'Dynamite 1', 'Can You Handle This', 'Lets Hear It Again', 'Youre Gonna Love This 1']
PH = ['003', '007', '016', '019', '026', '030', '031', '032', '035', '037', '039', '045', '052', '054', '056', '058', '060']
UP4 = {'C': 'E', 'D': 'F#', 'E': 'G#', 'F': 'A', 'G': 'B', 'A': 'C#', 'Eb': 'G'}  # four keys higher

os.makedirs(WORK + '/dl', exist_ok=True); credits = {}; made = {}
banks = json.load(open(get(RAVE + 'banks.json', 'banks.json'), encoding='utf8'))['banks']; lib = {x['file']: x for x in json.load(open(get(RAVE + 'library.json', 'library.json'), encoding='utf8'))['sounds']}
pads = {(p['file'].split('/')[0], p['name']): p for b in banks for p in b['pads'] if p}
meta = json.load(open(get('https://archive.org/metadata/producer-space-cc0-sample-library', 'ps.json'), encoding='utf8'))['files']; wavs = [f['name'] for f in meta if f['name'].lower().endswith('.wav')]
jobs = []
for folder, l in R.items():
    for bank, name, new in l:
        p = pads.get((bank, name))
        if not p: print('NOT FOUND', bank, name); continue
        n = new or name.upper()
        if folder == 'LOOPS': key = lib.get(p['file'], {}).get('note'); n += f" {p['bpm']}" + (f' {key}' if key else '')
        jobs.append((folder, n, RAVE + p['file'], 'rave', p))
for pre, names, d in (('DVS - ', SH, 'Dance Vocal Shouts/'), ('DVSV2 - ', SH2, 'Dance Vocal Shouts 2/')):
    for n in names:
        f = [w for w in wavs if w.endswith(f'{d}{pre}{n}.wav')]
        if f: jobs.append(('SHOUTS', re.sub(r' 1$', '', n).upper(), PS + urllib.parse.quote(f[0]), 'shout', None))
        else: print('NOT FOUND', n)
for n in PH:
    f = next(w for w in wavs if f'ETV Phrase - {n} - ' in w); t = re.search(r'- \d+ - (.*?) - 136 BPM - (\w+) (minor|Major)', f); jobs.append(('TRANCE VOCALS', f"{re.sub(r' [12]$', '', t[1]).upper()} 171 {UP4[t[2]]}{'M' if t[3] == 'minor' else ''}", PS + urllib.parse.quote(f), 'sung', None))
with cf.ThreadPoolExecutor(8) as ex: files = list(ex.map(lambda j: get(j[2]), jobs));
total = 0
for (folder, n, url, kind, p), f in zip(jobs, files):
    x, sr = load(f, folder in STEREO)
    if folder == 'LOOPS':  # exact length, so it repeats in time
        want = int(round(p['bars'] * 240 / p['bpm'] * sr)); off = len(x) - want; x = x[:want] if off >= 0 else np.concatenate([x, np.zeros((-off, x.shape[1]))]); y = finish(x, sr, .004); note = f'{off / sr * 1000:+.0f} ms against the bars' if abs(off) > sr * .05 else ''
        if note: print('   ', n, note)
    elif kind == 'sung': y = finish(rate(trim(x, sr), 2 ** (-4 / 12)), sr, .05)  # faster and 4 keys higher: 136 becomes 171 BPM
    else: y = finish(trim(x, sr), sr, .03, 3.5)
    path = f'{OUT}/HARDCORE/{folder}/{n}.wav'; k = 2
    while path in made: path = f'{OUT}/HARDCORE/{folder}/{n} {k}.wav'; k += 1
    made[path] = y; write(path, y); total += os.path.getsize(path); credits.setdefault(kind, []).append((path[len(OUT) + 1:], urllib.parse.unquote(url.split('/HEAD/')[-1].split('library/')[-1])))
# one long recording with pauses becomes single clips
x, sr = load(get(JP)); m = x[:, 0]; a_ = 1 / (sr * .02); e = np.sqrt(signal.lfilter([a_], [1, a_ - 1], m * m)); on = e > e.max() * .012; i = np.flatnonzero(np.diff(np.r_[0, on.astype(int), 0])); seg = []
for a, b in zip(i[::2], i[1::2]):
    if seg and a - seg[-1][1] < .28 * sr: seg[-1][1] = b
    else: seg.append([a, b])
jp = [finish(trim(x[max(0, a - int(.01 * sr)):b], sr), sr, .03) for a, b in seg if b - a > .12 * sr]
for k, y in enumerate(jp): path = f'{OUT}/HARDCORE/JAPANESE/JP VOICE {k + 1:02d}.wav'; write(path, y); total += os.path.getsize(path); credits.setdefault('jp', []).append((path[len(OUT) + 1:], f'clip {k + 1}'))
# kits: one instrument, a sound on every key
H = OUT + '/HARDCORE/'
KIT = {'HARDCORE': ['KICKS/' + k for k in ('ANTHEM C', 'ROTTERDAM', 'UPTEMPO', 'TIGHT PUNCH')] + ['DRUMS/' + k for k in ('ANTHEM CLAP', 'HALL CLAP', 'ANTHEM SNARE', 'RAVE SNARE', 'HAT', 'OPEN HAT', 'RIDE', 'CRASH', 'REVERSE CRASH')] + ['FX/IMPACT', 'FX/LASER', 'FX/AIR HORN'],
       'SHOUTS': ['SHOUTS/' + k for k in ('HEY', 'HEY 2', 'HO', 'LETS GO', 'LETS GO 2', 'COME ON', 'HERE WE GO', 'GO', 'YEAH', 'OH', 'EVERYBODY', 'LOUDER', 'ONE', 'TWO', 'THREE', 'FOUR')]}
for k, l in KIT.items():
    c, parts, n = [], [], 0
    for q in l: y = made[f'{H}{q}.wav']; c.append(n); parts.append(y); n += len(y)
    write(f'{OUT}/KITS/KIT {k}.wav', np.concatenate(parts), c); total += os.path.getsize(f'{OUT}/KITS/KIT {k}.wav')
c, parts, n = [], [], 0
for y in jp: c.append(n); parts.append(y); n += len(y)
write(f'{OUT}/KITS/KIT JAPANESE.wav', np.concatenate(parts), c); total += os.path.getsize(f'{OUT}/KITS/KIT JAPANESE.wav')
lic = urllib.request.urlopen('https://raw.githubusercontent.com/guillaumemonet/gabber-apckey25/HEAD/LICENSE', timeout=60).read().decode()
T = {'rave': 'Ravebench by Guillaume Monet, https://github.com/guillaumemonet/gabber-apckey25, MIT License (full text at the end)', 'shout': 'Producer Space, Dance Vocal Shouts 1 and 2, CC0 1.0, https://archive.org/details/producer-space-cc0-sample-library', 'sung': 'Producer Space, Euphoric Trance Vocals, CC0 1.0, same page. Played 1.26 times faster and 4 keys higher', 'jp': 'Japanese Female Alien/Robot Vocal SFX by RUOK, CC0 1.0, https://opengameart.org/content/japanese-female-alienrobot-vocal-sfx'}
with open(f'{OUT}/HARDCORE/CREDITS.txt', 'w', encoding='utf8', newline='\n') as f:
    f.write('Where the sounds in this folder come from. They were trimmed and levelled.\n')
    for k, l in credits.items(): f.write('\n' + T[k] + '\n' + ''.join(f'  {a}  <-  {b}\n' for a, b in l))
    f.write('\n' + lic)
print(len(made) + len(jp), 'sounds,', {k: sum(1 for p in made if f'/{k}/' in p) for k in [*R, 'SHOUTS', 'TRANCE VOCALS']}, 'JAPANESE', len(jp), round(total / 1e6, 1), 'MB')

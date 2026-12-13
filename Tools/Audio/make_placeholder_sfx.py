"""Makes the simple placeholder game sounds (original, synthesised) as SourceAssets/Audio/SFX/Game/SFX_<Name>.wav.
Run with any Python 3:  python Tools/Audio/make_placeholder_sfx.py   (it skips names that already have a file unless --all)."""
import math, os, random, struct, sys, wave

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'SourceAssets', 'Audio', 'SFX', 'Game')
random.seed(7)

def silence(d): return [0.0] * int(d * RATE)

def env(n, attack, release):
    a = max(1, int(attack * RATE)); out = []
    for i in range(n):
        g = min(1.0, i / a)
        if release > 0: g *= math.exp(-(i / RATE) / release)
        out.append(g)
    return out

def tone(f0, d, f1=None, shape='sine', vol=0.5, attack=0.005, release=0.15, vib=0.0, trem=0.0):
    n = int(d * RATE); f1 = f0 if f1 is None else f1; ph = 0.0; e = env(n, attack, release); out = []
    for i in range(n):
        t = i / n
        f = f0 * (f1 / f0) ** t if f0 > 0 and f1 > 0 else f0 + (f1 - f0) * t
        f *= 1 + vib * math.sin(2 * math.pi * 7 * i / RATE)
        ph += 2 * math.pi * f / RATE
        if shape == 'sine': v = math.sin(ph)
        elif shape == 'square': v = 1.0 if math.sin(ph) >= 0 else -1.0; v *= 0.6
        elif shape == 'saw': v = ((ph / math.pi) % 2) - 1; v *= 0.6
        else: v = math.sin(ph)
        if trem: v *= 0.6 + 0.4 * math.sin(2 * math.pi * trem * i / RATE)
        # fade the very end so nothing clicks
        tail = min(1.0, (n - i) / (0.004 * RATE))
        out.append(v * vol * e[i] * tail)
    return out

def noise(d, vol=0.5, cutoff=3000, attack=0.002, release=0.2, cutoff_end=None):
    n = int(d * RATE); e = env(n, attack, release); out = []; y = 0.0
    for i in range(n):
        c = cutoff if cutoff_end is None else cutoff + (cutoff_end - cutoff) * i / n
        a = 1 - math.exp(-2 * math.pi * c / RATE)
        y += a * (random.uniform(-1, 1) - y)
        tail = min(1.0, (n - i) / (0.004 * RATE))
        out.append(y * vol * e[i] * tail * 2)
    return out

def seq(*parts):
    out = []
    for p in parts: out += p
    return out

def mix(*parts):
    n = max(len(p) for p in parts); out = [0.0] * n
    for p in parts:
        for i, v in enumerate(p): out[i] += v
    return out

def notes(freqs, each, gap=0.0, **kw):
    return seq(*[seq(tone(f, each, **kw), silence(gap)) for f in freqs])

S = {
    'CoinPickup':       lambda: seq(tone(988, 0.06, shape='square', vol=0.3, release=0.05), tone(1319, 0.16, shape='square', vol=0.3, release=0.08)),
    'MoneySpent':       lambda: notes([880, 660], 0.09, shape='square', vol=0.25, release=0.06),
    'MoneyEarned':      lambda: notes([660, 880, 1175], 0.07, shape='square', vol=0.25, release=0.06),
    'ShopOpen':         lambda: notes([523, 659, 784, 1047], 0.07, vol=0.4, release=0.12),
    'ShopClose':        lambda: notes([1047, 784, 659, 523], 0.06, vol=0.4, release=0.1),
    'MenuMove':         lambda: tone(1200, 0.035, vol=0.35, release=0.02),
    'CantAfford':       lambda: seq(tone(140, 0.12, shape='square', vol=0.3, release=0.2), silence(0.05), tone(120, 0.18, shape='square', vol=0.3, release=0.2)),
    'MenuOpen':         lambda: tone(400, 0.14, 800, vol=0.4, release=0.2),
    'MenuBack':         lambda: tone(800, 0.12, 400, vol=0.4, release=0.2),
    'ItemEquip':        lambda: seq(noise(0.015, 0.4, 6000, release=0.01), tone(1047, 0.25, vol=0.35, release=0.12)),
    'WheelSelect':      lambda: tone(900, 0.03, vol=0.3, release=0.02),
    'WheelOpen':        lambda: mix(tone(300, 0.18, 700, vol=0.3, release=0.3), noise(0.18, 0.15, 1500, cutoff_end=5000, release=0.3)),
    'WheelClose':       lambda: mix(tone(700, 0.15, 300, vol=0.3, release=0.3), noise(0.15, 0.12, 5000, cutoff_end=1500, release=0.3)),
    'TipShown':         lambda: notes([784, 1047], 0.14, vol=0.3, release=0.15),
    'CalloutShown':     lambda: notes([1000, 1000, 1330], 0.07, gap=0.03, shape='square', vol=0.22, release=0.05),
    'ZoneFreed':        lambda: seq(notes([523, 659, 784], 0.11, vol=0.4, release=0.2), mix(tone(1047, 0.7, vol=0.35, release=0.4), tone(784, 0.7, vol=0.2, release=0.4), tone(659, 0.7, vol=0.2, release=0.4))),
    'ZoneEntered':      lambda: tone(330, 0.4, 392, vol=0.35, attack=0.05, release=0.3),
    'ObjectiveComplete':lambda: notes([659, 988], 0.13, vol=0.4, release=0.18),
    'MissionComplete':  lambda: seq(notes([523, 659, 784, 1047], 0.12, vol=0.35, release=0.2), mix(tone(523, 1.0, vol=0.25, release=0.6), tone(659, 1.0, vol=0.25, release=0.6), tone(784, 1.0, vol=0.25, release=0.6), tone(1047, 1.0, vol=0.25, release=0.6))),
    'Checkpoint':       lambda: mix(tone(1319, 0.6, vol=0.35, release=0.3), tone(1976, 0.6, vol=0.1, release=0.2)),
    'Caught':           lambda: mix(tone(600, 0.7, 150, shape='saw', vol=0.35, release=0.6), tone(605, 0.7, 152, shape='saw', vol=0.2, release=0.6)),
    'Dodge':            lambda: noise(0.22, 0.45, 800, cutoff_end=5000, attack=0.03, release=0.12),
    'LockOn':           lambda: notes([1500, 2000], 0.04, gap=0.02, vol=0.3, release=0.03),
    'LockOff':          lambda: notes([2000, 1500], 0.04, gap=0.02, vol=0.3, release=0.03),
    'ShieldBlock':      lambda: mix(tone(520, 0.45, vol=0.3, release=0.2), tone(1230, 0.45, vol=0.2, release=0.12), tone(1870, 0.45, vol=0.15, release=0.08), noise(0.05, 0.4, 7000, release=0.03)),
    'ThermosCapture':   lambda: tone(1200, 0.75, 200, vol=0.4, release=0.8, vib=0.03, trem=18),
    'ThermosEmpty':     lambda: tone(200, 0.6, 1200, vol=0.4, release=0.8, vib=0.03, trem=14),
    'CarDoorIn':        lambda: mix(noise(0.18, 0.6, 500, release=0.06), tone(90, 0.18, 60, vol=0.5, release=0.08)),
    'CarDoorOut':       lambda: seq(noise(0.03, 0.3, 3000, release=0.02), mix(noise(0.18, 0.5, 600, release=0.06), tone(100, 0.18, 70, vol=0.45, release=0.08))),
    'BusArrive':        lambda: mix(noise(1.0, 0.35, 4000, attack=0.02, release=0.5), tone(55, 1.0, 45, shape='saw', vol=0.25, release=0.6)),
    'DoorChange':       lambda: seq(noise(0.25, 0.25, 1000, cutoff_end=3000, attack=0.05, release=0.2), mix(noise(0.15, 0.5, 500, release=0.05), tone(80, 0.15, vol=0.4, release=0.06))),
    'CratePickUp':      lambda: mix(noise(0.12, 0.4, 700, release=0.05), tone(140, 0.12, 110, vol=0.3, release=0.05)),
    'CratePutDown':     lambda: mix(noise(0.2, 0.6, 450, release=0.07), tone(80, 0.2, 55, vol=0.5, release=0.08)),
    'GeneratorStart':   lambda: mix(tone(40, 1.6, 110, shape='saw', vol=0.35, attack=0.2, release=2.0), noise(1.6, 0.12, 900, attack=0.3, release=2.0)),
    'LampSwitch':       lambda: seq(noise(0.012, 0.6, 8000, release=0.008), tone(120, 0.25, shape='saw', vol=0.12, release=0.15)),
    'PortalSendBack':   lambda: mix(tone(300, 1.0, 1500, vol=0.35, attack=0.05, release=0.7, trem=9), noise(1.0, 0.12, 2000, cutoff_end=8000, attack=0.1, release=0.6)),
    'OrbRise':          lambda: tone(200, 0.6, 500, vol=0.3, attack=0.05, release=0.5, vib=0.05),
    'CarHorn':          lambda: mix(tone(400, 0.5, shape='square', vol=0.25, attack=0.01, release=2.0), tone(500, 0.5, shape='square', vol=0.25, attack=0.01, release=2.0)),
    'CarExplosion':     lambda: mix(noise(1.6, 0.9, 1200, cutoff_end=300, attack=0.003, release=0.5), tone(55, 1.2, 30, vol=0.6, release=0.4), noise(0.08, 0.5, 9000, release=0.04)),
    'CarDamage':        lambda: mix(noise(0.12, 0.5, 2500, release=0.05), tone(310, 0.2, vol=0.25, release=0.08), tone(740, 0.2, vol=0.15, release=0.05)),
}

def write(name, data):
    peak = max(1e-6, max(abs(v) for v in data)); g = 0.85 / peak if peak > 0.85 else 1.0
    path = os.path.join(OUT, 'SFX_%s.wav' % name)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(max(-1, min(1, v * g)) * 32767)) for v in data))
    return path

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    every = '--all' in sys.argv
    made = 0
    for name, make in S.items():
        if not every and os.path.exists(os.path.join(OUT, 'SFX_%s.wav' % name)):
            continue
        write(name, make()); made += 1
    print('made %d of %d sounds in %s' % (made, len(S), os.path.normpath(OUT)))

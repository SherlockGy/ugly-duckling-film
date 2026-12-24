# /// script
# requires-python = ">=3.12"
# dependencies = ["mido", "numpy", "scipy", "soundfile"]
# ///
"""《丑小鸭》原创配乐：按时间线逐镜写谱，用 MuseScore_General 采样音源演奏。
主题的第一个五度跳跃（D-A）就是"咕——"的呼唤，全片反复出现。"""

import json, random, subprocess
from pathlib import Path
import mido, numpy as np, soundfile as sf
from scipy.signal import fftconvolve, butter, sosfilt

root = Path(__file__).resolve().parents[1]
TL = json.loads((root / "assets/timeline.json").read_text())
S = {s["镜"]: s["起"] for s in TL["镜头"]}
END = TL["总长"]
SF = root / "assets/soundfont/MuseScore_General.sf3"
tmp = root / "build/audio/stems"
tmp.mkdir(parents=True, exist_ok=True)
random.seed(7)
SR = 48000
# 乐器：GM 音色号、声像、音量、混响量
INS = {
    "piano": (0, 58, 92),
    "celesta": (8, 78, 84),
    "glock": (9, 84, 58),
    "mbox": (10, 70, 96),
    "marimba": (12, 44, 88),
    "harp": (46, 40, 98),
    "pizz": (45, 60, 92),
    "strings": (48, 64, 88),
    "slow": (49, 58, 84),
    "trem": (44, 70, 62),
    "violin": (40, 48, 80),
    "cello": (42, 80, 92),
    "bass": (43, 76, 84),
    "choir": (52, 64, 66),
    "flute": (73, 56, 88),
    "oboe": (68, 66, 76),
    "ehorn": (69, 70, 84),
    "clar": (71, 74, 92),
    "bsn": (70, 80, 92),
    "horn": (60, 46, 84),
    "timp": (47, 64, 84),
}
notes, exprs = [], []
N = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def P(s):  # 音名转音高
    if isinstance(s, int):
        return s
    a = N[s[0]] + 12 * (int(s[-1]) + 1)
    return a + s.count("#") - s[1:].count("b")


def add(ins, t, d, p, v, hum=0.010):
    notes.append((ins, max(0, t + random.gauss(0, hum)), d, P(p), int(np.clip(v + random.gauss(0, 3), 8, 124))))


def swell(ins, *pts):
    exprs.extend((ins, pts[i], pts[i + 1]) for i in range(len(pts) - 1))  # [(t, 0..1)...]


class Cue:
    def __init__(s, t0, t1, bars, beats=3):
        s.t0, s.bar, s.b, s.n = t0, (t1 - t0) / bars, (t1 - t0) / bars / beats, beats

    def __call__(s, bar, beat=0):
        return s.t0 + bar * s.bar + beat * s.b


CH = {
    "D": "D3 F#3 A3 D4",
    "D/F#": "F#2 A3 D4 F#4",
    "Dadd9": "D3 A3 E4 F#4",
    "G": "G2 B3 D4 G4",
    "Gmaj7": "G2 B3 D4 F#4",
    "A": "A2 A3 C#4 E4",
    "A7": "A2 G3 C#4 E4",
    "Asus": "A2 A3 D4 E4",
    "Bm": "B2 F#3 B3 D4",
    "Bm9": "B2 F#3 C#4 D4",
    "Em": "E2 G3 B3 E4",
    "Em9": "E2 G3 D4 F#4",
    "F#": "F#2 A#3 C#4 F#4",
    "F#m": "F#2 A3 C#4 F#4",
    "C": "C3 G3 C4 E4",
    "Bb": "Bb2 F3 Bb3 D4",
    "Gm": "G2 Bb3 D4 G4",
    "Dm": "D3 F3 A3 D4",
}


def ch(c, up=0):
    return [P(x) + up for x in CH[c].split()]


def pad(ins, t, d, c, v, up=0, low=True):
    x = ch(c, up)
    for i, p in enumerate(x if low else x[1:]):
        add(ins, t + 0.012 * i, d * 1.04, p, v, 0.006)


def arp(ins, t, d, c, v, n=6, up=0, updown=True, octs=2):
    x = ch(c, up)
    seq = sum([[p + 12 * o for p in x] for o in range(octs)], [])
    seq = sorted(set(seq))
    seq = seq + seq[-2:0:-1] if updown else seq
    for i in range(n):
        add(ins, t + d * i / n, d / n * 2.6, seq[i % len(seq)], v * (1 if i == 0 else 0.82), 0.006)


def waltz(ins, c, bar, chd, v, up=0):  # 低音 + 两拍和弦
    x = ch(chd, up)
    add(ins, c(bar), c.b * 0.9, x[0], v)
    for b in (1, 2):
        for p in x[1:]:
            add(ins, c(bar, b), c.b * 0.6, p, v * 0.70)


def mel(ins, c, bar, s, v, up=0, leg=1.03):  # "D4:1 A4:2" 每个音:拍数
    b = 0
    for tok in s.split():
        n, l = tok.split(":")
        l = float(l)
        if n != "r":
            add(ins, c(bar, b), l * c.b * leg, P(n) + up, v * (1.06 if b % c.n == 0 else 0.96))
        b += l


def gliss(ins, t, d, lo, hi, v, scale=(0, 2, 4, 6, 7, 9, 11)):
    ps = [p for p in range(P(lo), P(hi) + 1) if (p - 2) % 12 in scale]
    ps = ps if d > 0 else ps[::-1]
    d = abs(d)
    for i, p in enumerate(ps):
        add(ins, t + d * (i / len(ps)) ** 0.85, 0.9, p, v * (0.6 + 0.4 * i / len(ps)), 0.003)


# 主题四句
A1 = "D4:1 A4:2 B4:1 A4:2 F#4:1.5 G4:.5 A4:1 E4:3"
A2 = "D4:1 A4:2 B4:1 D5:2 C#5:1 B4:1 A4:1 A4:3"
A3 = "B4:1 D5:2 A4:1 F#4:2 G4:1 A4:1 B4:1 F#4:3"
A4 = "E4:1 G4:2 F#4:1 A4:2 G4:1 F#4:1 E4:1 D4:3"
H1, H2, H3, H4 = "D G D/F# A".split(), "D G A D".split(), "G D/F# Em Bm".split(), "Em D/F# A7 D".split()


def call(ins, t, v, root_="D4", short=0.28, long=1.5):
    add(ins, t, short, root_, v * 0.85)
    add(ins, t + short * 0.92, long, P(root_) + 7, v)  # "咕——"


# ===== 夏 =====
c = Cue(S["s01"], S["s02"], 6)
for b, h in enumerate(["Dadd9", "Gmaj7"] + H1):
    arp("harp", c(b), c.bar, h, 46 + 3 * b, 9, 0, True, 2)
    pad("slow", c(b), c.bar, h, 34 + 4 * min(b, 3))
gliss("harp", c(2) - 0.9, 0.95, "D4", "D7", 58)
mel("flute", c, 2, A1, 66, 12)
mel("strings", c, 2, A1, 44, 0)
swell("slow", (0, 0.15), (4, 0.6), (8, 0.85), (13.5, 0.6))
for i, p in enumerate("A6 D6 E6 F#6 B6 A6 D7 F#6 E7 A6".split()):
    add("celesta", 0.5 + i * 0.42 + random.random() * 0.1, 1.2, p, 30 + 2 * i)
for k in range(3):
    add("glock", 5.45 + k * 0.35, 1.6, ["D6", "F#6", "A6"][k], 50)
    pad("celesta", 5.45 + k * 0.35, 1.2, "D", 32, 24, False)
c = Cue(S["s02"], S["s03"], 3)
for b, h in enumerate(["D", "G", "A"]):
    waltz("pizz", c, b, h, 50)
    pad("slow", c(b), c.bar, h, 34)
mel("clar", c, 0, "D4:1 A4:2 B4:1 D5:2 C#5:1 B4:1 A4:1", 62)
swell("slow", (S["s02"], 0.6), (S["s03"], 0.5))
c = Cue(S["s03"], S["s04"], 4)
for b, h in enumerate(["D", "Bm", "G", "A"]):
    waltz("pizz", c, b, h, 54)
    mel(
        "bsn",
        c,
        b,
        ["D3:.5 r:.5 F#3:.5 r:.5 A3:.5", "B2:.5 r:.5 D3:.5 r:.5 F#3:.5", "G2:.5 r:.5 B2:.5 r:.5 D3:.5", "A2:.5 r:.5 C#3:.5 r:.5 E3:.5"][b],
        48,
        0,
        0.6,
    )
for h, p in zip((2.6, 3.7, 4.7, 5.5), ("A5", "B5", "D6", "F#6")):
    t = S["s03"] + h
    add("celesta", t, 1.1, p, 70, 0.002)
    add("glock", t, 1.2, P(p) + 12, 44, 0.002)
    add("flute", t + 0.08, 0.16, P(p) - 2, 54, 0.002)
    add("flute", t + 0.22, 0.3, p, 60, 0.002)
c = Cue(S["s04"], S["s05"], 3)
for b, h in enumerate(["Em9", "Gmaj7", "Asus"]):
    pad("slow", c(b), c.bar, h, 40)
    arp("harp", c(b), c.bar, h, 36, 6)
mel("oboe", c, 0, "G4:1 A4:1 B4:1 A4:1 F#4:2 E4:3", 54)
swell("slow", (S["s04"], 0.55), (S["s05"], 0.45))
t = S["s05"]
gliss("harp", t + 0.1, -1.0, "D4", "A6", 44)
pad("slow", t, 2.4, "Bm9", 38)
pad("choir", t + 0.8, 1.8, "Gmaj7", 34)
for i, p in enumerate("F#5 A5 D6 C#6".split()):
    add("celesta", t + 1.0 + i * 0.33, 1, p, 40)
pad("strings", t + 2.4, 2.4, "Asus", 50)
gliss("harp", t + 2.5, 1.0, "A3", "A6", 50)
swell("strings", (t + 2.4, 0.25), (t + 4.4, 0.95), (t + 4.9, 0.3))
add("timp", t + 4.95, 0.6, "D3", 44)
for i, p in enumerate("D4 r F#4 A4 r G4 E4".split()):
    if p != "r":
        add("clar", t + 5.6 + i * 0.30, 0.22, p, 56)
for i, h in enumerate(["D", "A7"]):
    x = ch(h)
    add("pizz", t + 5.6 + i * 1.5, 0.4, x[0], 52)
    [add("pizz", t + 6.1 + i * 1.5, 0.3, p, 38) for p in x[1:]]
# 灰灰的宝宝：第一次"咕——"，之后单簧管独自回声
c = Cue(S["s06"], S["s06"] + 6.6, 3)
for b, h in enumerate(["D", "Em", "Asus"]):
    waltz("pizz", c, b, h, 46)
    pad("slow", c(b), c.bar, h, 30)
mel("bsn", c, 0, "D3:1 A3:1.5 F#3:.5 G3:1 B3:1 A3:1 G3:1 E3:2", 50)
call("clar", S["s06"] + 8.1, 60, "D4", 0.26, 1.1)
c = Cue(S["s07"], S["s08a"], 3)
for b, p in enumerate((("D4", "F4"), ("E4", "G4"), ("F#4", "A#4"))):
    for k, q in enumerate(p):
        add("pizz", c(b, k), 0.3, q, 54)
        add("oboe", c(b, k), 0.25, P(q) + 12, 48)
    add("bsn", c(b, 2), 0.3, ["Bb2", "C3", "F#2"][b], 46)
c = Cue(S["s08a"], S["s09"], 4)
for b, h in enumerate(H1):
    pad("strings", c(b), c.bar, h, 46)
    arp("harp", c(b), c.bar, h, 44, 6)
    add("bass", c(b), c.bar * 0.9, ch(h)[0] - 12 if ch(h)[0] > 40 else ch(h)[0], 44)
mel("violin", c, 0, A1, 62, 12)
mel("cello", c, 0, A1, 50, 0)
mel("horn", c, 0, "F#3:3 G3:3 A3:3 C#4:3", 40)
swell("strings", (S["s08a"], 0.4), (S["s08a"] + 4, 0.85), (S["s09"], 0.5))
# ===== 鸡院与离家 =====
t = S["s09"]
e = 8.6 / 32
for i in range(26):
    h = ["Bm", "Bm", "Em", "F#"][(i // 8) % 4]
    x = ch(h)
    if i % 4 == 0:
        add("bsn", t + i * e, 0.22, x[0], 62)
    elif i % 2 == 0:
        [add("pizz", t + i * e, 0.2, p, 48) for p in x[1:]]
for k, t1 in enumerate((3.7, 4.55, 5.6, 6.5)):  # 咯咯笑：双簧管与圆号断奏
    for i, p in enumerate(("F#5", "G5", "F#5", "E5", "D5")):
        add("oboe", t + t1 + i * 0.11, 0.08, P(p) - 2 * (k % 2), 54, 0.004)
        add("clar", t + t1 + i * 0.11, 0.08, P(p) - 14, 50, 0.004)
for i, p in enumerate("D4 C#4 B3 A#3".split()):
    add("cello", t + 7.0 + i * 0.42, 0.5, p, 50 - 4 * i)
c = Cue(S["s10"], S["s13"], 7)
for b, h in enumerate(["Bm", "G", "Bm9", "F#", "Bm", "Gmaj7", "Asus"]):
    arp("piano", c(b), c.bar, h, 40, 6)
    pad("slow", c(b), c.bar, h, 34)
mel("cello", c, 0, "B3:1 F#4:2 G4:1 F#4:2 D4:1.5 E4:.5 F#4:1 C#4:3", 62)
mel("ehorn", c, 4, "B3:1 F#4:2 G4:1 B4:2 A4:3", 54)
swell("slow", (S["s10"], 0.5), (S["s11"] + 4, 0.7), (S["s12"] + 1, 0.5), (S["s12"] + 4, 0.85), (S["s13"], 0.5))
add("celesta", S["s11"] + 4.35, 2.2, "F#6", 52, 0)
add("celesta", S["s11"] + 4.57, 2, "C#6", 34, 0)
c = Cue(S["s13"], S["s14a"], 3)
for b, h in enumerate(["Em9", "Bm9", "Asus"]):
    pad("slow", c(b), c.bar * 1.02, h, 34)
    arp("harp", c(b), c.bar, h, 30, 6)
mel("mbox", c, 0, "B5:1 D6:2 A5:1 F#5:2 E5:3", 50)
call("clar", S["s13"] + 2.5, 44, "D4", 0.3, 1.5)
swell("slow", (S["s13"], 0.4), (S["s13"] + 3, 0.7), (S["s14a"], 0.35))
t = S["s14a"]
for i in range(9):
    h = ["D", "G", "A"][min(2, i // 3)]
    x = ch(h)
    add("pizz", t + i * 0.42, 0.3, x[0] if i % 3 == 0 else x[1 + i % 3], 54)
for i, p in enumerate("A5 B5 D6 B5 A5 F#5 G5 A5 E5".split()):
    add("flute", t + 0.05 + i * 0.42, 0.34, p, 56)
t = S["s14b"]
pad("slow", t, 2.7, "Gmaj7", 36)
pad("slow", t + 2.6, 2.7, "D/F#", 36)
for i in range(30):
    add("marimba", t + i * 0.172, 0.3, random.choice("D5 E5 F#5 A5 B5 D6 A4 B4".split()), random.randint(26, 46), 0.03)
mel("clar", Cue(t + 0.4, t + 5.0, 2), 0, "B4:1 A4:1 F#4:1 E4:1.5 F#4:.5 D4:1", 48)
# ===== 秋 =====
c = Cue(S["s15"], S["s16"], 2)
for b, h in enumerate(["C", "G"]):
    pad("strings", c(b), c.bar, h, 44)
    arp("harp", c(b), c.bar, h, 48, 9)
mel("ehorn", c, 0, "D4:1 A4:2 G4:1.5 F#4:.5 D4:1", 62)
swell("strings", (S["s15"], 0.3), (S["s15"] + 2.5, 0.75), (S["s16"], 0.6))
c = Cue(S["s16"], S["s18"], 5)
for b, h in enumerate(["D", "C", "G", "D", "Asus"]):
    pad("strings", c(b), c.bar, h, 54, 12 if b > 2 else 0)
    pad("slow", c(b), c.bar, h, 46)
    arp("harp", c(b), c.bar, h, 46, 9)
    add("bass", c(b), c.bar * 0.95, ch(h)[0] - (12 if ch(h)[0] > 40 else 0), 52)
mel("horn", c, 0, "D4:1 A4:2 G4:1 E4:2 D4:1 B4:2", 66)
mel("horn", c, 0, "A3:1 D4:2 E4:1 C4:2 B3:1 D4:2", 48)
swell("strings", (S["s16"], 0.3), (S["s16"] + 5, 0.9), (S["s17"] + 2.6, 0.7), (S["s17"] + 4, 0.95), (S["s18"], 0.15))
for d in (3.15, 4.25):
    call("horn", S["s17"] + d, 74, "D4", 0.22, 0.95)
    call("horn", S["s17"] + d + 0.06, 56, "A3", 0.22, 0.9)
t = S["s18"]
add("violin", t, 6.4, "A5", 40)
add("violin", t, 6.4, "D6", 32)
pad("trem", t + 0.2, 6, "Bm9", 30)
call("clar", t + 2.0, 54, "D4", 0.3, 1.7)
call("mbox", t + 4.4, 50, "D5", 0.3, 1.6)
for i in range(6):
    add("timp", t + 0.6 + i * 0.9, 0.2, "D2", 30 + 2 * i)
    add("timp", t + 0.82 + i * 0.9, 0.2, "D2", 22 + 2 * i)
t = S["s19a"]
n = 32
e = 6.4 / n
for i in range(n):
    h = ["Bm", "G", "D", "A"][i // 8]
    x = ch(h)
    up = 0
    q = [x[1], x[2], x[3], x[2]][i % 4]
    add("strings", t + i * e, e * 0.9, q + 12, 56 + i * 0.6, 0.003)
    add("pizz", t + i * e, e * 0.8, q, 46, 0.003)
    if i % 4 == 0:
        add("bass", t + i * e, e * 3, x[0], 62)
        add("bsn", t + i * e, e * 1.6, x[0], 52)
mel("flute", Cue(t, t + 6.4, 4, 4), 0, "B4:1 D5:1 F#5:2 G5:1 F#5:1 D5:2 A5:1 F#5:1 A5:2 B5:1 A5:1 C#6:2", 66)
mel("violin", Cue(t, t + 6.4, 4, 4), 0, "B4:1 D5:1 F#5:2 G5:1 F#5:1 D5:2 A5:1 F#5:1 A5:2 B5:1 A5:1 C#6:2", 58)
for j in (2.4, 3.5, 4.6):
    gliss("harp", t + j - 0.15, 0.4, "D5", "D7", 44)
    add("timp", t + j + 0.62, 0.3, "A2", 52)
swell("strings", (t, 0.5), (t + 6.3, 1), (S["s20"] + 0.2, 0.6))
t = S["s19b"]
add("timp", t + 0.5, 0.8, "B2", 56)
pad("slow", t + 0.9, 2.6, "Gmaj7", 36)
pad("slow", t + 3.4, 2.8, "Em9", 32)
mel("cello", Cue(t + 1.0, t + 6.0, 2), 0, "D5:1.5 C#5:.5 A4:1 B4:1 F#4:2", 56)
call("horn", t + 3.6, 30, "D4", 0.25, 1.8)
# ===== 冬 =====
c = Cue(S["s20"], S["s22"], 4)
for b, h in enumerate(["Bm9", "Gmaj7", "Em9", "F#m"]):
    pad("slow", c(b), c.bar, h, 32, 12 if b < 2 else 0)
    [add("piano", c(b, k), c.b * 1.8, p, 34) for k, p in enumerate([ch(h)[0], ch(h)[2] + 12, ch(h)[3] + 12])]
for i in range(26):
    add(
        "celesta",
        S["s20"] + 0.4 + i * 0.36 + random.random() * 0.12,
        1.2,
        random.choice("F#6 D6 C#6 B5 A5 F#5 E6".split()),
        random.randint(18, 34),
        0.02,
    )
mel("violin", c, 1, "F#5:3 E5:2 D5:1 C#5:3", 40)
swell("slow", (S["s20"], 0.5), (S["s21"], 0.6), (S["s22"], 0.3))
c = Cue(S["s22"], S["s24"], 5)
for b, h in enumerate(["Bm", "G", "D/F#", "A", "D"]):
    pad("strings" if b > 1 else "slow", c(b), c.bar, h, 38 + 3 * b)
    arp("harp", c(b), c.bar, h, 34 + 2 * b, 6)
mel("mbox", c, 0, "r:3 " + A1, 60, 12)
mel("cello", c, 2, "F#3:1.5 G3:.5 A3:1 C#4:3 D4:3", 48)
swell("strings", (S["s22"] + 4, 0.3), (S["s23"] + 1, 0.8), (S["s24"], 0.5))
c = Cue(S["s24"], S["s25"], 4)
for b, h in enumerate(["D", "G", "D/F#", "Asus"]):
    pad("strings", c(b), c.bar, h, 56, 12)
    pad("choir", c(b), c.bar, h, 50)
    arp("harp", c(b), c.bar, h, 54, 12)
    arp("celesta", c(b), c.bar, h, 34, 12, 24)
    add("bass", c(b), c.bar * 0.95, ch(h)[0], 50)
mel("flute", c, 0, A1, 70, 12)
mel("violin", c, 0, A1, 66, 12)
mel("horn", c, 0, "A3:3 D4:3 D4:3 E4:3", 48)
gliss("harp", S["s24"] - 0.7, 0.8, "D4", "D7", 56)
swell("strings", (S["s24"], 0.5), (S["s24"] + 5, 0.9), (S["s25"], 0.3))
swell("choir", (S["s24"], 0.3), (S["s24"] + 4, 0.9), (S["s25"], 0.2))
# ===== 春 =====
t = S["s25"]
for k in range(8):
    add("celesta", t + 1.2 + k * 0.82, 1.1, ["D6", "A5", "B5", "F#5", "D6", "E6", "F#6", "A6"][k], 56, 0)
    add("pizz", t + 1.2 + k * 0.82, 0.4, ["D4", "A3", "G3", "D4", "Bm"[0] + "3", "G3", "A3", "D4"][k], 44, 0)
pad("slow", t + 0.2, 3.6, "Gmaj7", 30)
pad("slow", t + 3.8, 2.6, "Asus", 36)
for i, p in enumerate("D5 E5 F#5 A5 B5 C#6 D6".split()):
    add("flute", t + 4.0 + i * 0.34, 0.40, p, 48 + 3 * i)
pad("strings", t + 6.45, 1.8, "D", 48)
add("glock", t + 6.45, 1.5, "A6", 48)
gliss("harp", t + 6.0, 0.55, "D5", "D7", 48)
swell("slow", (t, 0.35), (t + 6, 0.8))
swell("strings", (t + 6.4, 0.7), (S["s26"], 0.4))
c = Cue(S["s26"], S["s27"], 3)
for b, h in enumerate(["Em9", "Gmaj7", "A"]):
    pad("strings", c(b), c.bar, h, 46 + 5 * b)
    arp("harp", c(b), c.bar, h, 42 + 5 * b, 9)
mel("clar", c, 0, "D4:1 A4:2", 58)
mel("oboe", c, 1, "B4:1 D5:2", 60)
mel("horn", c, 2, "A3:1 E4:1 A4:1", 62)
swell("strings", (S["s26"], 0.3), (S["s26"] + 2.6, 0.45), (S["s26"] + 5, 0.9), (S["s27"], 0.7))
t = S["s27"]
c = Cue(t, S["s28"], 2)
for i in range(24):
    add("timp", t + 2.6 + i * 0.095, 0.1, "A2", 30 + 2.4 * i, 0.004)
for b, h in enumerate(["Bm", "A7"]):
    pad("strings", c(b), c.bar, h, 60, 12 * b)
    pad("trem", c(b), c.bar, h, 50, 12)
    add("bass", c(b), c.bar, ch(h)[0], 58)
for i, p in enumerate("A3 B3 C#4 D4 E4 F#4 G4 A4 B4 C#5 D5 E5 F#5 G5 A5 B5 C#6".split()):
    add("violin", t + 1.4 + i * 0.205, 0.24, P(p) + 0, 52 + 2.4 * i, 0.003)
    add("horn", t + 1.4 + i * 0.205, 0.22, min(P(p), P("A4")), 40 + i, 0.003)
swell("strings", (t, 0.5), (t + 4.9, 1))
swell("trem", (t, 0.3), (t + 4.9, 1))
c = Cue(S["s28"], S["s29"], 4)
for b, h in enumerate(H1):
    pad("strings", c(b), c.bar, h, 76, 12)
    pad("slow", c(b), c.bar, h, 66)
    arp("harp", c(b), c.bar, h, 68, 12)
    pad("horn", c(b), c.bar, h, 54)
    add("bass", c(b), c.bar * 0.95, ch(h)[0], 74)
    add("timp", c(b), 0.7, ["D3", "G2", "A2", "A2"][b], 72)
    pad("choir", c(b), c.bar, h, 56, 12)
for ins, v, u in (("violin", 90, 12), ("flute", 82, 12), ("strings", 82, 12), ("horn", 70, 0), ("oboe", 66, 12)):
    mel(ins, c, 0, A1, v, u)
add("glock", c(0), 2, "D6", 66)
swell("strings", (S["s28"], 1), (S["s29"], 0.8))
c = Cue(S["s29"], S["s30"], 3)
for b, h in enumerate(["G", "Em9", "Asus"]):
    pad("slow", c(b), c.bar, h, 50 - 7 * b)
    arp("harp", c(b), c.bar, h, 44 - 5 * b, 6)
mel("flute", c, 0, "B4:1 D5:2 A4:1.5 G4:.5 F#4:1 E4:3", 58)
swell("slow", (S["s29"], 0.8), (S["s30"], 0.35))
# ===== 倒影 =====
t = S["s30"]
pad("trem", t, 5.6, "Bm9", 28, 12)
swell("trem", (t, 0.3), (t + 5, 0.55), (t + 9, 0.8), (t + 11.8, 0.95), (t + 12.4, 0.3))
for a, p in ((0.6, "D6"), (2.0, "A5"), (3.4, "B5"), (4.6, "F#5")):
    add("piano", t + a, 2.4, p, 38)
    add("celesta", t + a + 0.02, 2, P(p) + 12, 24)
c = Cue(t + 5.6, t + 12.0, 4)
for b, h in enumerate(["Bm", "G", "Em9", "Asus"]):
    pad("slow", c(b), c.bar, h, 38 + 7 * b)
    arp("harp", c(b), c.bar, h, 40 + 6 * b, 9, 0, False, 3)
    arp("celesta", c(b), c.bar, h, 28 + 4 * b, 9, 24, False)
    pad("trem", c(b), c.bar, h, 34 + 6 * b, 12)
mel("violin", c, 0, "F#5:3 G5:3 B5:2 A5:1 D6:3", 52)
mel("cello", c, 0, "B3:3 D4:3 G4:3 A4:3", 54)
swell("slow", (t + 5.6, 0.3), (t + 11.8, 1))
gliss("harp", t + 11.2, 0.85, "D4", "D7", 66)
for i in range(12):
    add("timp", t + 11.0 + i * 0.085, 0.1, "A2", 28 + 3 * i, 0.004)
c = Cue(t + 12.0, S["s32a"], 2)
for b, h in enumerate(["D", "G"]):
    pad("strings", c(b), c.bar, h, 78, 12)
    pad("slow", c(b), c.bar, h, 68)
    pad("choir", c(b), c.bar, h, 60, 12)
    arp("harp", c(b), c.bar, h, 66, 9)
    add("bass", c(b), c.bar, ch(h)[0], 72)
    pad("horn", c(b), c.bar, h, 52)
add("timp", t + 12.0, 1, "D3", 78)
add("glock", t + 12.0, 2.4, "D6", 62)
for ins, v, u in (("violin", 84, 12), ("horn", 78, 0), ("flute", 76, 12)):
    mel(ins, c, 0, "D4:1 A4:2 B4:1 A4:2", v, u)
swell("strings", (t + 12, 1), (t + 14, 0.85), (S["s32a"], 0.25))
swell("slow", (t + 12, 1), (S["s32a"], 0.3))
swell("choir", (t + 12, 0.9), (S["s32a"], 0.2))
t = S["s32a"]
pad("slow", t, 3.3, "D", 28)
call("clar", t + 1.2, 50, "D4", 0.26, 1.6)
t = S["s32b"]
for i, (ins, r) in enumerate((("horn", "D4"), ("oboe", "D5"), ("horn", "A3"), ("clar", "D4"))):
    call(ins, t + 0.10 + i * 0.05, 62, r, 0.24, 0.7)
    call(ins, t + 1.15 + i * 0.05, 66, r, 0.24, 1.0)
c = Cue(t + 2.3, S["s33"], 2)
for b, h in enumerate(["G", "A7"]):
    pad("strings", c(b), c.bar, h, 60)
    arp("harp", c(b), c.bar, h, 52, 9)
    add("bass", c(b), c.bar, ch(h)[0], 54)
mel("violin", c, 0, "B4:1 D5:2 C#5:1 B4:1 A4:1", 68, 12)
mel("horn", c, 0, "G3:1 B3:2 A3:3", 50)
swell("strings", (t + 2.2, 0.4), (t + 5, 0.9), (S["s33"], 0.4))
# ===== 重逢 =====
t = S["s33"]
pad("slow", t, 2.8, "D", 30)
mel("mbox", Cue(t, t + 2.8, 1), 0, "F#5:1 A5:1 D6:1", 40)
add("violin", t + 3.0, 2.2, "A5", 42)
call("clar", t + 3.9, 52, "D4", 0.28, 1.4)
pad("strings", t + 5.4, 2.9, "A7", 48)
swell("strings", (t + 5.4, 0.3), (t + 8.0, 0.9))
gliss("harp", t + 7.4, 0.8, "A3", "A6", 50)
c = Cue(S["s34"], S["s35"], 4)
for b, h in enumerate(H3):
    pad("strings", c(b), c.bar, h, 60)
    pad("slow", c(b), c.bar, h, 50)
    arp("harp", c(b), c.bar, h, 54, 6)
    add("bass", c(b), c.bar * 0.95, ch(h)[0], 56)
    pad("choir", c(b), c.bar, h, 38)
mel("violin", c, 0, A3, 72, 12)
mel("oboe", c, 0, A3, 56, 0)
mel("cello", c, 0, "D4:3 A3:3 B3:2 G3:1 D4:3", 58)
swell("strings", (S["s34"], 0.6), (S["s34"] + 4, 1), (S["s35"], 0.6))
c = Cue(S["s35"], S["s36"], 4)
for b, h in enumerate(H4):
    arp("piano", c(b), c.bar, h, 46, 6)
    pad("slow", c(b), c.bar, h, 38)
mel("piano", c, 0, A4, 66, 12)
mel("celesta", c, 0, A4, 34, 24)
mel("cello", c, 0, "B3:3 A3:3 G3:3 F#3:3", 48)
c = Cue(S["s36"], S["s36"] + 9.6, 4)
for b, h in enumerate(["D", "G", "Em9", "Asus"]):
    arp("harp", c(b), c.bar, h, 44, 6)
    pad("slow", c(b), c.bar, h, 40 - 3 * b)
mel("mbox", c, 0, "D5:1 A5:2 B5:1 A5:2 G5:1 F#5:1 E5:1 E5:3", 62)
mel("flute", c, 0, "D4:1 A4:2 B4:1 A4:2", 48, 12)
t = S["s36"] + 9.7
pad("slow", t, 4.2, "Dadd9", 40)
pad("choir", t, 4.0, "D", 32)
gliss("harp", t - 0.35, 0.9, "D4", "D7", 46)
add("glock", t + 0.5, 3, "D6", 44)
add("mbox", t + 0.02, 3, "D6", 56)
add("bass", t, 4, "D2", 44)
call("clar", t + 1.3, 42, "D4", 0.3, 2.2)


# ---------- 演奏 ----------
def render(names, out):
    mid = mido.MidiFile(ticks_per_beat=480)
    tr = mido.MidiTrack()
    mid.tracks.append(tr)
    ev = []
    chans = [c for c in range(16) if c != 9]
    tk = lambda t: int(round(t * 960))  # 120 拍/分
    for ins, c in zip(names, chans):
        prog, pan, vol = INS[ins]
        ev += [
            (0, 0, mido.Message("program_change", channel=c, program=prog)),
            (0, 0, mido.Message("control_change", channel=c, control=10, value=pan)),
            (0, 0, mido.Message("control_change", channel=c, control=7, value=vol)),
            (0, 0, mido.Message("control_change", channel=c, control=91, value=0)),
        ]
        for i, t, d, p, v in notes:
            if i == ins:
                ev += [
                    (tk(t), 2, mido.Message("note_on", channel=c, note=p, velocity=v)),
                    (tk(t + d), 1, mido.Message("note_off", channel=c, note=p)),
                ]
        for i, (t0, a), (t1, b) in exprs:
            if i == ins:
                for k in range(int((t1 - t0) / 0.08) + 1):
                    u = min(1, k * 0.08 / (t1 - t0))
                    ev.append(
                        (
                            tk(t0 + u * (t1 - t0)),
                            0,
                            mido.Message("control_change", channel=c, control=11, value=int(45 + 82 * (a + (b - a) * u))),
                        )
                    )
    ev.sort(key=lambda e: (e[0], e[1]))
    last = 0
    for t, _, m in ev:
        tr.append(m.copy(time=t - last))
        last = t
    f = tmp / f"{out}.mid"
    mid.save(f)
    w = tmp / f"{out}.wav"
    subprocess.run(
        ["fluidsynth", "-ni", "-q", "-R", "0", "-C", "0", "-g", "0.7", "-r", str(SR), "-F", str(w), str(SF), str(f)],
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    x, _ = sf.read(w)
    return x


L = int((END + 1.5) * SR)
used = [i for i in INS if any(n[0] == i for n in notes)]
mix = np.zeros((L, 2))
wet = np.zeros((L, 2))
SEND = {"piano": 0.30, "celesta": 0.5, "glock": 0.5, "mbox": 0.45, "pizz": 0.30, "bass": 0.15, "timp": 0.35, "marimba": 0.4, "bsn": 0.28}
from concurrent.futures import ThreadPoolExecutor

with ThreadPoolExecutor(6) as ex:
    stems = list(ex.map(lambda i: (i, render([i], "stem_" + i)), used))
for i, x in stems:
    x = x[:L]
    mix[: len(x)] += x
    wet[: len(x)] += x * SEND.get(i, 0.42)
rng = np.random.default_rng(3)
n = int(2.6 * SR)
tt = np.arange(n) / SR
ir = rng.normal(size=(n, 2)) * np.exp(-tt * 2.9)[:, None]
ir[: int(0.018 * SR)] = 0
ir = sosfilt(butter(2, [180, 6200], "band", fs=SR, output="sos"), ir, axis=0)
ir /= np.sqrt((ir**2).sum(0))
rev = np.stack([fftconvolve(wet[:, k], ir[:, k])[:L] for k in (0, 1)], 1)
y = mix + rev * 0.75
fade = np.ones(L)
k = int(1.8 * SR)
fade[-k:] = np.linspace(1, 0, k) ** 1.5
y *= fade[:, None]
pk = np.abs(y).max()
y *= 0.7 / pk
sf.write(root / "build/audio/music.wav", y, SR, subtype="PCM_24")
print(f"[作曲] 音符 {len(notes)}，乐器 {len(used)}，时长 {L / SR:.1f} 秒，归一前峰值 {pk:.2f}")

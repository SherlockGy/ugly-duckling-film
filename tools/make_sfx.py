# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy", "scipy", "soundfile"]
# ///
"""合成全片音效：make_sfx.py  → build/audio/ambience.wav（风、水、雨、虫鸟）与 build/audio/effects.wav（落笔、蛋壳、水花、扑翅等）"""

import json
from pathlib import Path
import numpy as np
import soundfile as sf
from scipy.signal import fftconvolve, butter, sosfilt

logPrefix = "[音效 合成]"
root = Path(__file__).resolve().parents[1]
TL = json.loads((root / "assets/timeline.json").read_text())
SR = 48000
END = TL["总长"] + 1.5
N = int(END * SR)
S = {m["镜"]: (m["起"], m["长"]) for m in TL["镜头"]}
rng = np.random.default_rng(11)
env = np.zeros((N, 2))
act = np.zeros((N, 2))
wet = np.zeros((N, 2))  # wet：送混响


def tax(d):
    return np.arange(int(d * SR)) / SR


def ss(a, b, x):
    x = np.clip((x - a) / (b - a), 0, 1)
    return x * x * (3 - 2 * x)


def noise(d, lo, hi, order=2):
    x = rng.standard_normal(int(d * SR) + 2000)
    y = sosfilt(butter(order, [lo, min(hi, 22000)], "band", fs=SR, output="sos"), x)[2000:]
    return y / (np.std(y) + 1e-9)


def put(bus, t, x, g=1.0, pan=0.0, send=0.0):
    i = int(t * SR)
    x = x[: max(0, N - i)]
    if i < 0 or len(x) == 0:
        return
    a = (pan + 1) * np.pi / 4
    st = np.stack([x * np.cos(a), x * np.sin(a)], 1) * g
    bus[i : i + len(x)] += st
    if send:
        wet[i : i + len(x)] += st * send


def smooth_rand(d, rate):  # 0..1 的缓慢随机起伏
    k = int(d * rate) + 4
    p = rng.random(k)
    x = np.linspace(0, k - 1.01, int(d * SR))
    i = x.astype(int)
    f = x - i
    f = f * f * (3 - 2 * f)
    return p[i] * (1 - f) + p[i + 1] * f


def span(a, b, fade=1.2):  # 从镜头 a 开头到镜头 b 结尾，两端淡入淡出
    t0, t1 = S[a][0] - fade * 0.5, S[b][0] + S[b][1] + fade * 0.5
    t0 = max(0, t0)
    d = min(t1, END) - t0
    t = tax(d)
    return t0, d, ss(0, fade, t) * (1 - ss(d - fade, d, t))


# ---------- 环境 ----------
def wind(a, b, g, lo=180, hi=700, whistle=0.0):
    t0, d, e = span(a, b)
    for pan in (-0.7, 0.7):
        m = 0.35 + 0.65 * smooth_rand(d, 0.45)
        put(env, t0, noise(d, lo, hi) * e * m, g, pan)
        if whistle:
            put(env, t0, noise(d, 820, 1050, 3) * e * smooth_rand(d, 0.6) ** 3, g * whistle, pan * 0.6)


def leaves(a, b, g):  # 树叶、芦苇沙沙
    t0, d, e = span(a, b)
    for pan in (-0.8, 0.8):
        put(env, t0, noise(d, 2200, 7500, 1) * e * (0.15 + 0.85 * smooth_rand(d, 0.5) ** 2), g, pan)


def lap(a, b, g):  # 水面轻拍
    t0, d, e = span(a, b)
    for pan in (-0.5, 0.5):
        put(env, t0, noise(d, 250, 1100, 1) * e * (0.1 + 0.9 * smooth_rand(d, 1.6) ** 3), g, pan)
    for k in range(int(d * 0.9)):
        drop(t0 + rng.random() * d, g * 1.1, rng.uniform(500, 1100), rng.uniform(-0.8, 0.8), bus=env)


def drop(t, g, f=900, pan=0.0, bus=None, d=0.16):  # 水滴：频率上滑的短正弦
    x = tax(d)
    ph = 2 * np.pi * np.cumsum(f * (1 + 1.4 * (x / d) ** 1.5)) / SR
    put(act if bus is None else bus, t, np.sin(ph) * np.exp(-x * 26) * ss(0, 0.003, x), g, pan, 0.5)


def bird(t, g, f, pan, kind):  # 几种简单的鸟鸣音型
    seq = {
        0: [(0, 0.09, 1, 1.25), (0.13, 0.09, 1.2, 1.0), (0.27, 0.16, 1.1, 1.4)],
        1: [(i * 0.085, 0.05, 1.3, 0.95) for i in range(6)],
        2: [(0, 0.22, 1.0, 1.12), (0.30, 0.30, 1.12, 0.9)],
    }[kind]
    for o, d, a, b in seq:
        x = tax(d)
        u = x / d
        fr = f * (a + (b - a) * u) * (1 + 0.012 * np.sin(2 * np.pi * 38 * x))
        y = np.sin(2 * np.pi * np.cumsum(fr) / SR)
        y += 0.18 * np.sin(4 * np.pi * np.cumsum(fr) / SR)
        put(env, t + o, y * np.sin(np.pi * u) ** 1.2, g * rng.uniform(0.7, 1), pan, 1.2)


def birds(a, b, g, every):
    t0, d, _ = span(a, b, 0.1)
    t = t0 + rng.random() * every
    while t < t0 + d - 1:
        bird(t, g * rng.uniform(0.4, 1), rng.uniform(2300, 4300), rng.uniform(-0.9, 0.9), int(rng.integers(0, 3)))
        t += every * rng.uniform(0.5, 1.6)


def crickets(a, b, g):
    t0, d, e = span(a, b)
    for f, r, pan in ((4150, 2.6, -0.6), (4480, 2.1, 0.55), (3870, 1.7, 0.1)):
        x = tax(d)
        gate = (np.sin(2 * np.pi * r * x + pan) > 0.25) * np.clip(np.sin(2 * np.pi * 31 * x), 0, 1)
        k = np.hanning(240)
        gate = fftconvolve(gate, k / k.sum(), "same")
        put(env, t0, np.sin(2 * np.pi * f * x) * gate * e, g, pan, 0.4)


def rain(a, b, g):
    t0, d, e = span(a, b, 0.8)
    for pan in (-0.8, 0.8):
        put(env, t0, noise(d, 1500, 9000, 1) * e, g, pan)
    n = int(d * 42)
    for t, pan, f in zip(t0 + rng.random(n) * d, rng.uniform(-0.7, 0.7, n), rng.uniform(700, 2600, n)):  # 打在大叶子上
        x = tax(0.05)
        put(
            env,
            t,
            noise(0.05, f * 0.7, f * 1.4) * np.exp(-x * 110),
            g * rng.uniform(0.8, 3.2) * float(np.interp(t - t0, [0, 0.8, d - 0.8, d], [0, 1, 1, 0])),
            pan,
        )


birds("s01", "s08b", 0.026, 1.5)
lap("s01", "s02", 0.010)
leaves("s01", "s09", 0.0045)
lap("s08b", "s08b", 0.013)
birds("s09", "s09", 0.016, 2.2)
wind("s10", "s12", 0.012)
leaves("s10", "s12", 0.0045)
crickets("s13", "s13", 0.0075)
wind("s13", "s13", 0.007)
birds("s14a", "s14a", 0.02, 1.4)
leaves("s14a", "s14a", 0.005)
rain("s14b", "s14b", 0.0085)
wind("s15", "s19b", 0.015)
leaves("s15", "s19b", 0.006)
lap("s15", "s15", 0.007)
wind("s20", "s23", 0.016, 200, 900, 0.35)
wind("s24", "s24", 0.014, 300, 1300)
birds("s25", "s27", 0.020, 1.7)
lap("s26", "s27", 0.010)
wind("s28", "s28", 0.024, 250, 1200)
birds("s29", "s36", 0.017, 2.3)
lap("s29", "s36", 0.008)
leaves("s25", "s36", 0.0035)


# ---------- 动作 ----------
def swish(t, d, g, pan0=-0.5, pan1=0.5, lo=900, hi=6500):  # 毛刷划过画布
    x = tax(d)
    u = x / d
    y = noise(d, lo, hi, 1) * np.sin(np.pi * u**0.7) ** 1.5
    grain = 0.55 + 0.45 * smooth_rand(d, 60)
    i = int(t * SR)
    y = (y * grain)[: max(0, N - i)]
    if len(y):
        a = (pan0 + (pan1 - pan0) * u[: len(y)] + 1) * np.pi / 4
        act[i : i + len(y)] += np.stack([y * np.cos(a), y * np.sin(a)], 1) * g


def brushes(t0, t1, n, g, d=(0.28, 0.7), dens=lambda u: 1.0):
    for k in range(n):
        u = (k + rng.random()) / n
        a, b = rng.uniform(-0.8, 0.8, 2)
        swish(t0 + (t1 - t0) * u, rng.uniform(*d), g * rng.uniform(0.5, 1) * dens(u), a, b, rng.uniform(600, 1500), rng.uniform(4000, 8000))


def crack(t, g, pan=0.0, n=7, spread=0.14):  # 蛋壳：一簇很短的脆响
    for k in range(n):
        x = tax(0.03)
        f = rng.uniform(1700, 4800)
        y = np.sin(2 * np.pi * f * x) * np.exp(-x * 260) + 0.6 * noise(0.03, 2500, 9000) * np.exp(-x * 420)
        put(act, t + rng.random() ** 1.6 * spread, y, g * rng.uniform(0.35, 1), pan + rng.uniform(-0.1, 0.1), 0.25)


def pop(t, g, f=420, pan=0.0):
    x = tax(0.11)
    put(act, t, np.sin(2 * np.pi * np.cumsum(f * (1 + 1.6 * x / 0.11)) / SR) * np.exp(-x * 32) * ss(0, 0.004, x), g, pan, 0.4)


def bell(t, g, f, pan=0.0, d=1.8):  # 清亮的星光声
    x = tax(d)
    y = sum(
        a * np.sin(2 * np.pi * f * m * x) * np.exp(-x * q) for m, a, q in ((1, 1, 2.6), (2.01, 0.35, 4.5), (3.02, 0.14, 7), (5.4, 0.06, 12))
    )
    put(act, t, y * ss(0, 0.004, x), g, pan, 1.6)


def sparkle(t0, t1, n, g, lo=74, hi=98, scale=(0, 2, 4, 7, 9)):  # D 大调五声音阶内随机闪烁
    ks = [62 + 12 * o + s for o in range(4) for s in scale]
    ks = [k for k in ks if lo <= k <= hi]
    for _ in range(n):
        bell(t0 + (t1 - t0) * rng.random(), g * rng.uniform(0.3, 1), 440 * 2 ** ((int(rng.choice(ks)) - 69) / 12), rng.uniform(-0.8, 0.8))


def flap(t, g, d=0.34, lo=110, hi=900, pan=0.0):  # 一次扇翅：低沉的风声
    x = tax(d)
    u = x / d
    put(act, t, (noise(d, lo, hi, 1) + 0.35 * noise(d, 1800, 5000, 1) * u) * np.sin(np.pi * u**0.75) ** 2, g, pan, 0.25)


def splash(t, g, pan=0.0, d=0.45):
    x = tax(d)
    put(act, t, noise(d, 700, 5200, 1) * np.exp(-x * 11) * ss(0, 0.012, x), g, pan, 0.3)
    for _ in range(5):
        drop(t + rng.uniform(0.03, 0.35), g * 1.3, rng.uniform(600, 1500), pan + rng.uniform(-0.3, 0.3))


def step_snow(t, g, pan=0.0):
    x = tax(0.22)
    put(
        act,
        t,
        noise(0.22, 500, 3800, 1) * (np.exp(-x * 20) + 0.6 * np.exp(-(((x - 0.11) / 0.035) ** 2))) * (0.4 + 0.6 * smooth_rand(0.22, 220)),
        g,
        pan,
        0.1,
    )


def cloth(t, d, g, pan=0.0):
    x = tax(d)
    put(act, t, noise(d, 400, 2600, 1) * np.sin(np.pi * x / d) * (0.3 + 0.7 * smooth_rand(d, 14)), g, pan, 0.1)


T = lambda s: S[s][0]
brushes(0.35, 10.6, 34, 0.032, dens=lambda u: 1 - 0.45 * u)  # 白纸上画出池塘
for k in range(3):
    swish(T("s01") + 5.0 + k * 0.35, 0.55, 0.038, -0.5 + k * 0.4, -0.2 + k * 0.4)
    bell(T("s01") + 5.7 + k * 0.35, 0.020, (587.3, 740, 880)[k], -0.4 + k * 0.4)
for h, p in zip((2.6, 3.7, 4.7, 5.5), (-0.3, -0.1, 0.15, 0.3)):
    crack(T("s03") + h - 1.9, 0.05, p, 4, 0.5)
    crack(T("s03") + h - 0.15, 0.10, p, 9)
    pop(T("s03") + h + 0.12, 0.075, 430 + 60 * p, p)
for o in (3.4, 4.1, 4.75):
    crack(T("s05") + o, 0.10, 0.1, 6)
crack(T("s05") + 5.0, 0.14, 0.1, 12, 0.2)
pop(T("s05") + 5.25, 0.09, 330, 0.1)
swish(T("s05") + 0.3, 1.6, 0.010, 0.8, -0.8, 300, 2500)
cloth(T("s08a") + 0.3, 1.2, 0.012, 0.1)
for k in range(9):
    splash(T("s08b") + 0.3 + k * 0.58, 0.009, -0.6 + 0.13 * k)
for o in (2.0, 3.0, 4.2):
    cloth(T("s09") + o, 0.4, 0.010, rng.uniform(-0.6, 0.6))
for k in range(8):
    cloth(T("s13") + 0.4 + k * 0.62, 0.30, 0.008, 0.15 + 0.05 * k)
for k in range(5):
    cloth(T("s14a") + 0.2 + k * 0.42, 0.25, 0.010, -0.3 + 0.1 * k)
for k in range(4):
    splash(T("s14a") + 2.1 + k * 0.42, 0.020, 0.05 + 0.08 * k)
brushes(T("s15"), T("s15") + 2.6, 13, 0.030)
for k in range(14):
    flap(T("s16") + 0.6 + k * 0.52, 0.010 + 0.0012 * k, 0.36, 120, 700, -0.7 + 0.1 * k)
for k in range(12):
    flap(T("s17") + 0.1 + k * 0.50, 0.022, 0.38, 110, 800, rng.uniform(-0.5, 0.5))
for k in range(17):
    flap(T("s19a") + 0.3 + k * 0.33, 0.011, 0.16, 400, 2400, -0.2 + 0.03 * k)
for k in range(8):
    cloth(T("s19a") + 0.5 + k * 0.66, 0.22, 0.011, -0.1)
cloth(T("s19b") + 0.35, 0.45, 0.024, 0)  # 跌坐在草里
brushes(T("s20"), T("s20") + 2.6, 13, 0.026)
for k in range(4):
    step_snow(T("s22") + 0.15 + k * 0.48, 0.036, 0.5 - 0.1 * k)
cloth(T("s22") + 2.6, 1.0, 0.013, 0.2)
cloth(T("s22") + 4.3, 1.5, 0.020, 0)
sparkle(T("s24") + 0.3, T("s24") + 8.8, 30, 0.011)
swish(T("s24"), 1.6, 0.016, -0.6, 0.6, 300, 3000)
for k in range(7):
    flap(T("s24") + 0.8 + k * 1.15, 0.012, 0.55, 110, 700, rng.uniform(-0.7, 0.7))
brushes(T("s25"), T("s25") + 2.4, 12, 0.028)
for k in range(9):
    drop(T("s25") + 0.75 + k * 0.82 + 0.30, 0.060, (880, 1050)[k % 2], 0.35, d=0.20)
for k, n in enumerate((74, 76, 78, 81, 86)):
    bell(T("s25") + 4.0 + k * 0.20, 0.018, 440 * 2 ** ((n - 69) / 12), -0.2 + 0.08 * k)
flap(T("s26") + 0.8, 0.012, 0.3)
flap(T("s26") + 1.3, 0.012, 0.3)
flap(T("s26") + 2.9, 0.060, 1.5, 90, 900)
flap(T("s26") + 5.3, 0.034, 0.5)
flap(T("s26") + 6.1, 0.034, 0.5)
for k in range(6):
    splash(T("s27") + 0.15 + k * 0.36, 0.042 - 0.003 * k, -0.5 + 0.14 * k)
for k in range(6):
    flap(T("s27") + 0.28 + k * 0.952, 0.060, 0.48, 90, 900, -0.45 + 0.16 * k)
for k in range(6):
    flap(T("s28") + 0.25 + k * 1.366, 0.034, 0.62, 90, 700)
splash(T("s29") + 0.3, 0.006)
sparkle(T("s30") + 5.8, T("s30") + 9.6, 34, 0.014)
swish(T("s30") + 5.8, 3.6, 0.018, 0.5, -0.7, 500, 5000)
brushes(T("s30") + 5.8, T("s30") + 9.4, 12, 0.012)
flap(T("s30") + 12.1, 0.050, 1.5, 90, 900)
for k in range(9):
    splash(T("s32b") + 0.5 + k * 0.66, 0.008, rng.uniform(-0.8, 0.8))
cloth(T("s33") + 2.9, 0.4, 0.016)
splash(T("s34") + 1.4, 0.012, -0.2)
splash(T("s34") + 2.4, 0.010, 0.3)
cloth(T("s34") + 4.2, 0.9, 0.014)
sparkle(T("s35") + 2.0, T("s35") + 6.4, 8, 0.008)
brushes(T("s36") + 4.0, T("s36") + 9.6, 20, 0.020, dens=lambda u: 1 - 0.6 * u)

# 混响：衰减噪声脉冲响应，给鸟鸣、星光、水滴一点空间
x = tax(1.9)
ir = np.stack([rng.standard_normal(len(x)), rng.standard_normal(len(x))], 1) * np.exp(-x * 3.6)[:, None]
ir[: int(0.012 * SR)] = 0
ir = sosfilt(butter(1, [250, 6500], "band", fs=SR, output="sos"), ir, axis=0)
ir /= np.sqrt((ir**2).sum(0))
act += np.stack([fftconvolve(wet[:, c], ir[:, c])[:N] for c in range(2)], 1) * 0.30

out = root / "build/audio"
out.mkdir(parents=True, exist_ok=True)
for name, b in (("ambience", env), ("effects", act)):
    b *= (1 - ss(TL["总长"] - 1.2, TL["总长"] + 0.3, np.arange(N) / SR))[:, None]
    sf.write(out / f"{name}.wav", b, SR, subtype="PCM_24")
    print(logPrefix, name, f"峰值 {np.abs(b).max():.3f} 均方根 {20 * np.log10(np.sqrt((b**2).mean()) + 1e-9):.1f} dB")

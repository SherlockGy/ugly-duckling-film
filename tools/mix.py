# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy", "scipy", "soundfile", "pyloudnorm"]
# ///
"""终混：mix.py  旁白按时间线落位，配乐在旁白处避让，叠加环境与动作音效 → build/audio/mix.wav（48k/24bit）"""

import json
from pathlib import Path
import numpy as np
import pyloudnorm as pyln
import soundfile as sf
from scipy.ndimage import maximum_filter1d, uniform_filter1d
from scipy.signal import butter, fftconvolve, resample_poly, sosfilt

logPrefix = "[混音 终混]"
root = Path(__file__).resolve().parents[1]
SR = 48000
TL = json.loads((root / "assets/timeline.json").read_text())
END = TL["总长"]
N = int(END * SR)
VOICE, TARGET, PEAK = -17.5, -16.0, 10 ** (-1.6 / 20)  # 旁白句响度、成片响度、真峰值上限
meter = pyln.Meter(SR)


def load(p):
    x, sr = sf.read(p, always_2d=True)
    x = resample_poly(x, SR, sr, axis=0) if sr != SR else x
    x = np.repeat(x, 2, 1) if x.shape[1] == 1 else x
    y = np.zeros((N, 2))
    n = min(N, len(x))
    y[:n] = x[:n]
    return y


# 旁白：逐句取出，响度向目标靠拢八成，保留一点轻重
voice = np.zeros((N, 2))
act = np.zeros(N)
cache = {}
for v in TL["旁白"]:
    f = root / v["文件"]
    if f not in cache:
        a, sr = sf.read(f, always_2d=True)
        cache[f] = resample_poly(a.mean(1), SR, sr) if sr != SR else a.mean(1)
    a = cache[f]
    i0, i1 = max(0, int((v["源起"] - 0.06) * SR)), min(len(a), int(v["源尾"] * SR))
    x = sosfilt(butter(2, 75, "high", fs=SR, output="sos"), a[i0:i1]).copy()
    k = int(0.02 * SR)
    x[:k] *= np.linspace(0, 1, k)
    k = max(1, min(int(0.08 * SR), int((v["源尾"] - v["源止"]) * SR)))
    x[-k:] *= np.linspace(1, 0, k)  # 只在说完之后的静音里淡出
    l = meter.integrated_loudness(np.pad(x, (0, max(0, SR // 2 - len(x)))))
    x *= 10 ** ((VOICE - l) * 0.8 / 20) * 10 ** ((VOICE - VOICE) / 20)
    # 最后一个字若比整句轻太多，平滑抬高一点（最多 3.5 dB），孩子也听得清
    t0 = int((v["字"][-1][1] - v["起"] + v["源起"]) * SR) - i0
    t1 = int(v["源止"] * SR) - i0
    lv = lambda y: 10 * np.log10((y**2).mean() + 1e-12)
    up = float(np.clip((lv(x[:t0]) - lv(x[t0:t1]) - 4) * 0.7, 0, 3.5))
    r = int(0.08 * SR)
    g = np.zeros(len(x))
    g[max(0, t0 - r) :] = up
    x *= 10 ** (uniform_filter1d(g, r, mode="nearest") / 20)
    p = int(v["起"] * SR) - (int(v["源起"] * SR) - i0)
    e = min(N, p + len(x))
    voice[p:e] += x[: e - p, None] * 0.7071 * 1.4142
    act[max(0, int((v["起"] - 0.40) * SR)) : min(N, int((v["止"] + 0.50) * SR))] = 1

# 很轻的房间余韵（混响时间约 0.45 秒，比人声低 21 dB）：让每句收尾自然落下
rg = np.random.default_rng(7)
L = int(0.6 * SR)
ir = rg.standard_normal((L, 2)) * np.exp(-6.9 * np.arange(L) / (0.45 * SR))[:, None]
ir[: int(0.012 * SR)] = 0
ir = sosfilt(butter(2, [250, 5200], "band", fs=SR, output="sos"), ir, axis=0)
wet = np.stack([fftconvolve(voice[:, c], ir[:, c])[:N] for c in range(2)], 1)
wet *= 10 ** (-21 / 20) * np.sqrt((voice[act > 0] ** 2).mean() / (wet[act > 0] ** 2).mean())
dry = voice.copy()
voice += wet

# 配乐：慢速整平（太轻的段落抬、太响的段落压，只走一半差距），旁白处再让 7 dB
mus = load(root / "build/audio/music.wav")
w = int(3.0 * SR)
rms = 10 * np.log10(uniform_filter1d((mus**2).mean(1), w, mode="nearest") + 1e-9)
lvl = np.clip((-25 - rms) * 0.5, -5, 7) * np.clip((rms + 62) / 12, 0, 1)
lvl = uniform_filter1d(lvl, w, mode="nearest")
duck = uniform_filter1d(uniform_filter1d(act, int(0.35 * SR), mode="nearest"), int(0.35 * SR), mode="nearest")
mus = mus * 10 ** ((lvl - 7.0 * duck + 1.0) / 20)[:, None]
env = load(root / "build/audio/ambience.wav") * 10 ** (-2.0 * duck / 20)[:, None]
fx = load(root / "build/audio/effects.wav") * 10 ** ((3.0 - 3.0 * duck) / 20)[:, None]
# 配乐太满的句子再多让一点，保证旁白至少比背景高 13 dB（最多再让 6 dB）
more = np.zeros(N)
p2 = lambda x: 10 * np.log10((x**2).mean() + 1e-12)
for v in TL["旁白"]:
    a, b = int(v["起"] * SR), int(v["止"] * SR)
    more[max(0, a - int(0.4 * SR)) : b + int(0.5 * SR)] = np.clip(
        max(
            13 - (p2(voice[a:b]) - p2((mus + env + fx)[a:b])),
            14 - (p2(voice[b - int(0.3 * SR) : b]) - p2((mus + env + fx)[b - int(0.3 * SR) : b])),
        ),
        0,
        7,
    )  # 整句、句尾 0.3 秒都要压得住背景
more = uniform_filter1d(uniform_filter1d(more, int(0.4 * SR), mode="nearest"), int(0.4 * SR), mode="nearest")
mus = mus * 10 ** (-1.15 * more / 20)[:, None]
fx = fx * 10 ** (-0.9 * more / 20)[:, None]
env = env * 10 ** (-0.6 * more / 20)[:, None]
mix = voice + mus + env + fx
mix *= 10 ** ((TARGET - meter.integrated_loudness(mix)) / 20)
out = root / "build/audio"
out.mkdir(parents=True, exist_ok=True)
sf.write(out / "voice_track.wav", dry, SR, subtype="PCM_24")
sf.write(out / "background_track.wav", mus + env + fx, SR, subtype="PCM_24")  # 供 check_voice.py 验收；旁白轨是加余韵之前的干声


def limit(x, ceil, look=0.004, rel=0.12):  # 前瞻限幅：按 4 倍过采样峰值求增益，平滑释放
    pk = np.abs(resample_poly(x, 4, 1, axis=0)).max(1)
    pk = pk[: len(x) * 4].reshape(-1, 4).max(1)
    need = np.maximum(pk / ceil, 1)
    k = int(look * SR)
    g = maximum_filter1d(need, 2 * k + 1)
    r = np.exp(-1 / (rel * SR))
    G = np.log(g)
    from scipy.signal import lfilter

    # 释放段用逐块近似：先取滑动最大，再指数平滑，两者取大
    slow = lfilter([1 - r], [1, -r], maximum_filter1d(G, int(0.06 * SR)))
    G = uniform_filter1d(np.maximum(G, slow), k)
    return x * np.exp(-G)[:, None], 20 * np.log10(np.exp(G.max()))


for _ in range(2):
    mix, red = limit(mix, PEAK)
    mix *= 10 ** ((TARGET - meter.integrated_loudness(mix)) / 20)
mix, red2 = limit(mix, PEAK)
f = int(0.6 * SR)
mix[-f:] *= np.linspace(1, 0, f)[:, None] ** 1.5
out = root / "build/audio"
out.mkdir(parents=True, exist_ok=True)
sf.write(out / "mix.wav", mix, SR, subtype="PCM_24")
on = act > 0.5
db = lambda x: 10 * np.log10((x**2).mean() + 1e-12)
print(logPrefix, f"成片响度 {meter.integrated_loudness(mix):.1f} LUFS，最大限幅 {red:.1f}/{red2:.1f} dB，采样峰值 {np.abs(mix).max():.3f}")
bg = mus + env + fx
worst = sorted(
    (db(voice[int(v["起"] * SR) : int(v["止"] * SR)]) - db(bg[int(v["起"] * SR) : int(v["止"] * SR)]), v["号"], v["镜"]) for v in TL["旁白"]
)
print(
    logPrefix, "旁白比背景高（dB），最小几句：", [(round(a, 1), b, c) for a, b, c in worst[:8]], "中位", round(worst[len(worst) // 2][0], 1)
)

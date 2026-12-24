# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy", "scipy", "soundfile"]
# ///
"""验收：逐句把混音里的旁白轨与原始录音按 10 毫秒对比，确认首尾没有被剪、没有提前淡出，并量最后一个字比背景高多少"""

import json, sys
from pathlib import Path
import numpy as np
import soundfile as sf
from scipy.signal import butter, resample_poly, sosfilt

root = Path(__file__).resolve().parents[1]
SR = 48000
H = 480
V = json.loads((root / "assets/timeline.json").read_text())["旁白"]
vo, bg = (sf.read(root / f"build/audio/{n}.wav")[0].mean(1) for n in ("voice_track", "background_track"))
C = {}
bad = []
snr = []
lv = lambda x: 10 * np.log10((x[: len(x) // H * H].reshape(-1, H) ** 2).mean(1) + 1e-11)
for i, v in enumerate(V):
    f = root / v["文件"]
    if f not in C:
        x, sr = sf.read(f)
        C[f] = sosfilt(butter(2, 75, "high", fs=SR, output="sos"), resample_poly(x if x.ndim == 1 else x.mean(1), SR, sr))
    # 原始录音：从本句开头一直取到下一句开头，任何还在响的声音都必须出现在旁白轨里
    nx = V[i + 1]["源起"] - 0.08 if i + 1 < len(V) and V[i + 1]["文件"] == v["文件"] else len(C[f]) / SR
    raw = C[f][int(v["源起"] * SR) : int(nx * SR)]
    t0 = int(v["起"] * SR)
    got = np.pad(vo[t0 : t0 + len(raw)], (0, max(0, t0 + len(raw) - len(vo))))
    a, b = lv(raw), lv(got)
    on = a > np.percentile(a, 90) - 40
    d = (b - a)[on]
    dev = np.median(d) - d.min()  # 只看有没有被削弱，句尾允许抬高
    last = np.nonzero(on)[0][-1] * 0.01
    e = int((v["起"] + last) * SR)
    s = 10 * np.log10((vo[e - int(0.30 * SR) : e] ** 2).mean() + 1e-11) - 10 * np.log10((bg[e - int(0.30 * SR) : e] ** 2).mean() + 1e-11)
    snr.append((round(float(s), 1), v["号"]))
    if dev > 0.8:
        bad.append((v["号"], round(float(dev), 1)))
print(f"[旁白完整性] {len(V)} 句，与原始录音不一致的：{bad or '无'}；最后 0.3 秒旁白比背景高（dB）最小几句：{sorted(snr)[:8]}")
sys.exit(bool(bad))

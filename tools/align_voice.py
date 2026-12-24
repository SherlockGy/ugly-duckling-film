# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy", "soundfile"]
# ///
"""用字级时间戳把成组录音对应到每一句，再按录音的真实能量校正：接口标注的字尾比人声实际收尾早 0.13～0.42 秒，直接照用会吞掉最后一个字"""

import json, re
from pathlib import Path
import numpy as np
import soundfile as sf

root = Path(__file__).resolve().parents[1]
out = root / "assets/voice"
clean = lambda s: re.sub(r"<#[\d.]+#>|[^\u4e00-\u9fff]", "", s)
res = []
HOP = 0.01  # 能量分析步长（秒）


def energy(p):  # 每 10 毫秒一个能量值（dB）
    x, sr = sf.read(p)
    x = x if x.ndim == 1 else x.mean(1)
    h = int(HOP * sr)
    n = len(x) // h
    return 10 * np.log10((x[: n * h].reshape(n, h) ** 2).mean(1) + 1e-10), len(x) / sr


def true_end(e, t, limit, pk):  # 从标注句尾往后找，连续 0.25 秒安静（低于峰值 44 dB）才算说完
    k = max(0, int(t / HOP) - 5)
    w = int(0.25 / HOP)
    lim = min(len(e), int(limit / HOP))
    while k < lim and not (e[k : k + w] < pk - 44).all():
        k += 1
    return min(k * HOP, limit)


def true_onset(e, a, b, pk):  # 句中停顿：在 a～b 之间找最长的安静段，返回（安静开始, 安静结束），找不到返回 None
    i0, i1 = max(0, int(a / HOP)), min(len(e), int(b / HOP))
    q = e[i0:i1] < pk - 34
    best = (0, 0)
    k = 0
    while k < len(q):
        j = k
        while j < len(q) and q[j]:
            j += 1
        if j - k > best[1] - best[0] and j < len(q):
            best = (k, j)
        k = j + 1
    return ((i0 + best[0]) * HOP, (i0 + best[1]) * HOP) if best[1] - best[0] >= 7 else None


for g in json.loads((root / "assets/script.json").read_text()):
    words = []
    for seg in json.loads((out / f"{g['组']}.words.json").read_text()):
        for w in seg.get("timestamped_words", []):
            for ch in clean(w["word"]):
                words.append((ch, w["time_begin"] / 1000, w["time_end"] / 1000))
    k = 0
    for i, s in enumerate(g["句"]):
        t = clean(s)
        got = "".join(w[0] for w in words[k : k + len(t)])
        res.append(
            {
                "号": len(res) + 1,
                "组": g["组"],
                "起": round(words[k][1], 3),
                "止": round(words[min(k + len(t), len(words)) - 1][2], 3),
                "文": re.sub(r"<#[\d.]+#>", "", s),
                "对上": got == t,
                "字": [[w[0], round(w[1], 3), round(w[2], 3)] for w in words[k : k + len(t)]],
            }
        )
        k += len(t)
    if k != len(words):
        print("[切句 对齐检查]", g["组"], "字数不一致", k, len(words))
# 能量校正：句尾取真实收尾，句中标点处取真实停顿
for i, r in enumerate(res):
    wav = out / f"{r['组']}.wav"
    e, total = energy(wav)
    pk = float(np.percentile(e[int(r["起"] / HOP) : int(r["止"] / HOP)], 97))
    nxt = res[i + 1]["起"] - 0.05 if i + 1 < len(res) and res[i + 1]["组"] == r["组"] else total
    r["标注止"] = r["止"]
    r["止"] = round(true_end(e, r["止"], nxt, pk), 3)
    r["可用尾"] = round(min(nxt, r["止"] + 0.30), 3)
    r["字"][-1][2] = r["止"]
    han = [k for k, c in enumerate(r["文"]) if "\u4e00" <= c <= "\u9fff"]
    for k in range(1, len(han)):
        if han[k] - han[k - 1] > 1 and "—" not in r["文"][han[k - 1] : han[k]]:  # 两字之间隔着标点
            g = true_onset(e, r["字"][k - 1][1] + 0.06, r["字"][k][2] + 0.45, pk)
            if g:
                r["字"][k - 1][2], r["字"][k][1] = round(g[0], 3), round(g[1], 3)
                r["字"][k][2] = max(r["字"][k][2], round(g[1] + 0.08, 3))
(out / "lines.json").write_text(json.dumps(res, ensure_ascii=False, indent=0))
for r in res:
    print(
        r["号"],
        r["组"],
        f"{r['起']:.2f}-{r['止']:.2f} 长{r['止'] - r['起']:.2f} 句尾补回{r['止'] - r['标注止']:.2f}",
        "" if r["对上"] else "【对不上】",
        r["文"][:26],
    )

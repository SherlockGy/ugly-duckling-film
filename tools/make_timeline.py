"""由镜头时长、叠化和旁白落点推出全片时间线，供配乐、音效、字幕、合成共用。"""

import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
durs = [(a, float(b)) for a, b in (l.split() for l in (root / "assets/shots.tsv").read_text().splitlines() if l.strip())]
# 与下一镜叠化的秒数；没有列出的都是硬切（换季镜头自带"在旧画上重新落笔"的转场）
XF = {"s08b": 0.5, "s12": 0.8, "s13": 0.8, "s14a": 0.4, "s17": 0.4, "s23": 1.0, "s29": 0.8, "s34": 0.9, "s35": 0.9}
# 旁白第几句 -> (镜头, 镜头内起点)
VO = {
    1: ("s01", 11.2),
    2: ("s02", 0.8),
    3: ("s03", 0.6),
    4: ("s04", 0.6),
    5: ("s05", 0.3),
    6: ("s06", 0.4),
    7: ("s07", 0.5),
    8: ("s08a", 0.5),
    9: ("s09", 0.5),
    10: ("s10", 0.9),
    11: ("s11", 0.9),
    12: ("s12", 0.9),
    13: ("s13", 1.4),
    14: ("s14a", 0.7),
    15: ("s15", 1.6),
    16: ("s16", 0.9),
    17: ("s17", 0.4),
    18: ("s18", 0.9),
    19: ("s19a", 0.4),
    20: ("s20", 1.7),
    21: ("s21", 0.8),
    22: ("s22", 0.8),
    23: ("s23", 0.8),
    24: ("s24", 1.4),
    25: ("s25", 0.6),
    26: ("s26", 0.7),
    27: ("s27", 0.6),
    28: ("s28", 1.0),
    29: ("s29", 0.8),
    30: ("s30", 1.2),
    31: ("s30", 8.0),
    32: ("s32a", 0.3),
    33: ("s33", 0.7),
    34: ("s34", 0.9),
    35: ("s35", 1.2),
    36: ("s36", 1.2),
}
t = 0
shots = []
for k, d in durs:
    shots.append({"镜": k, "起": round(t, 3), "长": d, "叠化": XF.get(k, 0)})
    t += d - XF.get(k, 0)
st = {s["镜"]: s["起"] for s in shots}
lines = json.loads((root / "assets/voice/lines.json").read_text())
vo = []
for l in lines:
    k, off = VO[l["号"]]
    g = st[k] + off
    f = root / f"assets/voice/{l['组']}.wav"
    vo.append(
        {
            "号": l["号"],
            "镜": k,
            "文件": str(f.relative_to(root)),
            "源起": l["起"],
            "源止": l["止"],
            "源尾": l["可用尾"],
            "起": round(g, 3),
            "止": round(g + l["止"] - l["起"], 3),
            "文": l["文"],
            "字": [[c, round(a - l["起"] + g, 3), round(b - l["起"] + g, 3)] for c, a, b in l["字"]],
        }
    )
out = {"总长": round(t, 3), "镜头": shots, "旁白": vo}
(root / "assets/timeline.json").write_text(json.dumps(out, ensure_ascii=False, indent=1))
if __name__ == "__main__":
    print("总长", out["总长"])
    print(" ".join(f"{s['镜']}@{s['起']:.1f}" for s in shots))
    for a, b in zip(vo, vo[1:]):
        if b["起"] - a["止"] < 0.5:
            print("[时间线 间隔检查] 过近", a["号"], b["号"], round(b["起"] - a["止"], 2))

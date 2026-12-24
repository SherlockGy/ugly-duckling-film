# /// script
# requires-python = ">=3.12"
# dependencies = ["pillow"]
# ///
"""把旁白做成字幕图与 SRT：make_subtitles.py 输出目录 宽 高  → 每条一张透明 PNG、list.json，以及 assets/subtitles.srt"""

import json
import re
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

logPrefix = "[字幕 生成]"
root = Path(__file__).resolve().parents[1]
out = Path(sys.argv[1])
W, H = int(sys.argv[2]), int(sys.argv[3])
out.mkdir(parents=True, exist_ok=True)
TL = json.loads((root / "assets/timeline.json").read_text())
FONT = str(root / "assets/fonts/LXGWWenKai-Medium.ttf")
MAXN = 17  # 每屏最多字数
# 手工断句："|" 处换屏；没有列出的句子按句读自动断
CUT = {
    2: "芦苇丛里，鸭妈妈趴在窝上，|等啊，等啊，等她的宝宝。",
    3: "咔嚓！咔嚓！蛋壳裂开了。|小鸭子一个一个钻出来：|“嘎嘎！嘎嘎！”",
    6: "他个头大大的，绒毛灰灰的，|一张嘴，声音也和别人不一样：|“咕————”",
    7: "小鸭子们歪着头看他：|“咦？你怎么不像我们呀？”",
    8: "鸭妈妈用翅膀搂住他：|“你看，他游得多好呀。|他是我的宝宝。”",
    9: "可是，院子里的鸡见了他，|都咯咯地笑：|“好丑的小鸭子！好丑的小鸭子！”",
    11: "丑小鸭低下头，看看水里的自己。|灰灰的，孤零零的。",
    18: "丑小鸭愣住了。|那声音，和他的，一模一样。",
    26: "丑小鸭伸了伸翅膀。|咦？翅膀怎么变得这么大，|这么有力气？",
    32: "“咕————”他轻轻地叫了一声。|“咕————咕————”|大家都游过来，围住了他。",
    33: "芦苇丛里，有一只鸭妈妈，|忽然抬起了头。|这个声音，她认得。",
    34: "她张开翅膀，像从前那样，|搂住了他：|“宝宝，我等到你啦。”",
    36: "你也一样。|不着急，慢慢长。",
}


def split(v):  # 按句读断开，再把过短的并到一屏；每屏时刻取自逐字时刻
    text, chars = v["文"], v["字"]
    pos, k = [], 0
    for i, c in enumerate(text):
        if k < len(chars) and c == chars[k][0]:
            pos.append((i, chars[k][1], chars[k][2]))
            k += 1
    ends = [i + 1 for i, c in enumerate(text) if c in "。！？" or (c in "，：")]
    segs, s = [], 0
    for e in ends:
        while e < len(text) and text[e] in "”’":
            e += 1
        if e > s:
            segs.append((s, e))
            s = e
    if s < len(text):
        segs.append((s, len(text)))
    rows = []
    for a, b in segs:
        hard = rows and text[rows[-1][1] - 1] in "。！？”" and (b - rows[-1][0]) > 13
        if rows and b - rows[-1][0] <= MAXN and not hard:
            rows[-1] = (rows[-1][0], b)
        else:
            rows.append((a, b))
    if v["号"] in CUT:
        assert CUT[v["号"]].replace("|", "") == text, (v["号"], text)
        rows, s = [], 0
        for part in CUT[v["号"]].split("|"):
            rows.append((s, s + len(part)))
            s += len(part)
    res = []
    for a, b in rows:
        t = [(x, y) for i, x, y in pos if a <= i < b]
        res.append([text[a:b].strip(), t[0][0] if t else v["起"], t[-1][1] if t else v["止"]])
    res[0][1], res[-1][2] = v["起"], v["止"]
    return res


items = [r for v in TL["旁白"] for r in split(v)]
for i, r in enumerate(items):  # 提前一点出现，停留到下一条之前
    nxt = items[i + 1][1] if i + 1 < len(items) else TL["总长"]
    r[1] = max(0, r[1] - 0.10)
    r[2] = min(r[2] + 0.45, nxt - 0.12) if nxt - r[2] > 0.1 else nxt - 0.10
f = ImageFont.truetype(FONT, round(H * 0.052))
man = []
for i, (txt, a, b) in enumerate(items):
    show = re.sub(r"[，。：]$", "", txt).replace("————", "——")
    im = Image.new("RGBA", (W, round(H * 0.13)), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    w = d.textlength(show, font=f)
    xy = ((W - w) / 2, round(H * 0.022))
    sh = Image.new("L", im.size, 0)
    ImageDraw.Draw(sh).text(xy, show, font=f, fill=255, stroke_width=round(H * 0.0055), stroke_fill=255)
    sh = sh.filter(ImageFilter.GaussianBlur(H * 0.0042)).point(lambda v: min(255, int(v * 1.15)))
    im.paste((38, 30, 52, 255), (0, 0), sh.point(lambda v: int(v * 0.72)))
    ImageDraw.Draw(im).text(xy, show, font=f, fill=(255, 252, 244, 255), stroke_width=round(H * 0.0016), stroke_fill=(52, 40, 66, 255))
    p = out / f"{i:03d}.png"
    im.save(p)
    man.append({"图": p.name, "起": round(a, 3), "止": round(b, 3), "文": show, "宽占比": round(w / W, 3)})
(out / "list.json").write_text(json.dumps(man, ensure_ascii=False, indent=1))
ts = lambda t: f"{int(t // 3600):02d}:{int(t % 3600 // 60):02d}:{int(t % 60):02d},{int(round(t % 1 * 1000)) % 1000:03d}"
(root / "assets/subtitles.srt").write_text("".join(f"{i + 1}\n{ts(m['起'])} --> {ts(m['止'])}\n{m['文']}\n\n" for i, m in enumerate(man)))
bad = [m["文"] for m in man if m["止"] - m["起"] < 0.7 or m["宽占比"] > 0.9]
print(logPrefix, len(man), "条；过短或过宽：", bad)
for m in man:
    print(m["起"], m["止"], m["文"])

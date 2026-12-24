# /// script
# requires-python = ">=3.12"
# dependencies = ["pillow"]
# ///
"""拼接成片：assemble.py 分镜目录 字幕目录 工作目录 宽 高 输出.mp4 [无字幕]
按硬切点把全片分段，一段一段编码（同时只打开这一段的几个镜头），再无损拼接并合入终混音轨。已编码的段自动跳过"""

import json
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from memory_guard import run

logPrefix = "[合成 成片]"
root = Path(__file__).resolve().parents[1]
shots, subs, work = map(Path, sys.argv[1:4])
W, H = int(sys.argv[4]), int(sys.argv[5])
dst = Path(sys.argv[6])
nosub = "无字幕" in sys.argv[7:]
work.mkdir(parents=True, exist_ok=True)
if dst.exists():
    raise SystemExit(f"{logPrefix} 输出已存在，不覆盖：{dst}")
TL = json.loads((root / "assets/timeline.json").read_text())
FPS = 24
END = TL["总长"]
NF = round(END * FPS)
f = lambda t: round(t * FPS)
seq = TL["镜头"]
SUBS = json.loads((subs / "list.json").read_text())
T0 = 278.6  # 片尾字出现时刻

# 片尾字：褪回白纸之后写上"慢慢长"
ink = Image.new("RGBA", (W, H), (0, 0, 0, 0))
d = ImageDraw.Draw(ink)
ft = ImageFont.truetype(str(root / "assets/fonts/LXGWWenKai-Medium.ttf"), round(H * 0.105))
txt = "慢 慢 长"
d.text(((W - d.textlength(txt, font=ft)) / 2, H * 0.085), txt, font=ft, fill=(92, 70, 58, 255))
ink.save(work / "end.png")
bh = Image.open(subs / "000.png").height
Image.new("RGBA", (W, bh), (0, 0, 0, 0)).save(work / "blank.png")

groups, i = [], 0
while i < len(seq):
    j = i
    while seq[j]["叠化"] and j + 1 < len(seq):
        j += 1
    groups.append((i, j))
    i = j + 1
mr, crf = ("58M", "16") if W > 1920 else ("14M", "17")
ENC = [
    "-an",
    "-c:v",
    "libx264",
    "-threads",
    "8",
    "-preset",
    "medium",
    "-crf",
    crf,
    "-profile:v",
    "high",
    "-pix_fmt",
    "yuv420p",
    "-maxrate",
    mr,
    "-bufsize",
    mr,
    "-g",
    "24",
    "-keyint_min",
    "24",
    "-sc_threshold",
    "0",
    "-color_primaries",
    "bt709",
    "-color_trc",
    "bt709",
    "-colorspace",
    "bt709",
    "-color_range",
    "tv",
    "-r",
    str(FPS),
    "-video_track_timescale",
    "12288",
]
parts, total = [], 0
for g, (a, b) in enumerate(groups):
    s0, s1 = f(seq[a]["起"]), f(seq[b]["起"] + seq[b]["长"]) if b < len(seq) - 1 else NF
    n = s1 - s0
    total += n
    part = work / f"seg{g:02d}{'_nosub' if nosub else ''}.mp4"
    parts.append(part)
    if part.exists():
        continue
    inp, flt = [], []
    for k in range(a, b + 1):
        m = f(seq[k]["起"] + seq[k]["长"]) - f(seq[k]["起"])
        inp += ["-threads", "4", "-i", str(shots / f"{seq[k]['镜']}.mp4")]
        flt.append(
            f"[{k - a}:v]setpts=N/{FPS}/TB,tpad=stop_mode=clone:stop=3,trim=end_frame={m},setpts=N/{FPS}/TB,fps={FPS},settb=1/{FPS},format=yuv420p,setsar=1[v{k}]"
        )
    lab, acc = f"v{a}", f(seq[a]["起"] + seq[a]["长"]) - s0
    for k in range(a, b):
        ov = f(seq[k]["起"] + seq[k]["长"]) - f(seq[k + 1]["起"])
        flt.append(f"[{lab}][v{k + 1}]xfade=transition=fade:duration={ov / FPS:.6f}:offset={(acc - ov) / FPS:.6f}[x{k + 1}]")
        lab = f"x{k + 1}"
        acc += f(seq[k + 1]["起"] + seq[k + 1]["长"]) - f(seq[k + 1]["起"]) - ov
    idx = b - a + 1
    if b == len(seq) - 1:
        t0 = T0 - s0 / FPS
        inp += ["-loop", "1", "-framerate", str(FPS), "-t", f"{n / FPS + 1:.3f}", "-i", str(work / "end.png")]
        flt.append(
            f"[{idx}:v]format=yuva420p,fade=t=in:st={t0:.4f}:d=1.6:alpha=1[ink];[{lab}][ink]overlay=0:0:eof_action=pass,fade=t=out:st={(n / FPS) - 1.1:.4f}:d=1.1:color=0xE6E3DC[e]"
        )
        lab = "e"
        idx += 1
    if not nosub:  # 本段字幕：空白与字幕图按整帧排成一条轨
        rows, cur = [], s0
        for m in SUBS:
            x, y = max(cur, f(m["起"])), min(s1, f(m["止"]))
            if y <= x:
                continue
            if x > cur:
                rows.append((work / "blank.png", x - cur))
            rows.append((subs / m["图"], y - x))
            cur = y
        rows.append((work / "blank.png", s1 - cur + 3))
        lst = work / f"sub{g:02d}.txt"
        lst.write_text(
            "ffconcat version 1.0\n" + "".join(f"file '{p}'\nduration {q / FPS:.6f}\n" for p, q in rows) + f"file '{rows[-1][0]}'\n"
        )
        inp += ["-f", "concat", "-safe", "0", "-i", str(lst)]
        flt.append(f"[{idx}:v]fps={FPS},format=yuva420p[sub];[{lab}][sub]overlay=0:{H - bh + round(H * 0.006)}:eof_action=pass[s]")
        lab = "s"
    flt.append(f"[{lab}]trim=end_frame={n},format=yuv420p[out]")
    tmp = work / f".{part.name}"
    rc, gb, sec = run(
        [
            "ffmpeg",
            "-v",
            "error",
            "-y",
            "-filter_threads",
            "4",
            *inp,
            "-filter_complex",
            ";".join(flt),
            "-map",
            "[out]",
            *ENC,
            "-frames:v",
            str(n),
            str(tmp),
        ],
        part.stem,
    )
    if rc:
        raise SystemExit(f"{logPrefix} {part.stem} 编码失败 {rc}")
    tmp.rename(part)
    print(logPrefix, part.stem, seq[a]["镜"], "→", seq[b]["镜"], f"{n} 帧，{sec:.0f} 秒，峰值 {gb:.1f} GB", flush=True)
assert total == NF, (total, NF)
lst = work / "concat.txt"
lst.write_text("ffconcat version 1.0\n" + "".join(f"file '{p}'\n" for p in parts))
tmp = work / f".mux_{dst.name}"
rc, gb, sec = run(
    [
        "ffmpeg",
        "-v",
        "error",
        "-y",
        "-f",
        "concat",
        "-safe",
        "0",
        "-i",
        str(lst),
        "-i",
        str(root / "build/audio/mix.wav"),
        "-map",
        "0:v",
        "-map",
        "1:a",
        "-c:v",
        "copy",
        "-c:a",
        "aac",
        "-b:a",
        "320k",
        "-ar",
        "48000",
        "-t",
        f"{NF / FPS:.6f}",
        "-movflags",
        "+faststart",
        str(tmp),
    ],
    "合流",
)
if rc:
    raise SystemExit(f"{logPrefix} 合流失败 {rc}")
dst.parent.mkdir(exist_ok=True)
tmp.rename(dst)
print(logPrefix, "完成", dst, f"{NF} 帧，{dst.stat().st_size / 2**30:.2f} GB")

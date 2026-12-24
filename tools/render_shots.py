"""逐镜渲染：render_shots.py 渲染程序 输出目录 宽 高 [镜头…]。严格一次一个镜头；已完成的镜头自动跳过；换季镜头叠在上一镜末帧上"""

import subprocess
import sys
from pathlib import Path

from memory_guard import run

root = Path(__file__).resolve().parents[1]

logPrefix = "[出片 逐镜渲染]"
film, out, W, H = sys.argv[1], Path(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
out.mkdir(parents=True, exist_ok=True)
dur = dict(l.split() for l in (root / "assets/shots.tsv").read_text().splitlines() if l.strip())
prev = {"s15": "s14b", "s20": "s19b", "s25": "s24"}
for id in sys.argv[5:] or list(dur):
    dst, tmp = out / f"{id}.mp4", out / f".{id}.tmp.mp4"
    if dst.exists():
        print(logPrefix, id, "已有，跳过", flush=True)
        continue
    cmd = [film, str(root / "src"), id, str(W), str(H), "movie", str(tmp), dur[id]]
    back = out / f".{id}.back.rgba"
    if id in prev:
        raw = subprocess.run(
            ["ffmpeg", "-v", "error", "-sseof", "-0.2", "-i", str(out / f"{prev[id]}.mp4"), "-pix_fmt", "rgba", "-f", "rawvideo", "-"],
            capture_output=True,
            check=True,
        ).stdout
        back.write_bytes(raw[-W * H * 4 :])
        del raw
        cmd.append(str(back))
    log = out / f"{id}.log"
    with open(log, "w") as f:
        rc, gb, sec = run(cmd, id, stderr=f)
    back.unlink(missing_ok=True)
    txt = log.read_text()
    if rc or "编码返回 0" not in txt:
        raise SystemExit(f"{logPrefix} {id} 失败，返回 {rc}：{txt[-300:]}")
    tmp.rename(dst)
    print(logPrefix, id, f"{sec:.0f} 秒，内存峰值 {gb:.1f} GB", "笔触超限" if "超过上限" in txt else "", flush=True)

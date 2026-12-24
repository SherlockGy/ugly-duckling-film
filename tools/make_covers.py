# /// script
# requires-python = ">=3.12"
# dependencies = ["pillow"]
# ///
"""出发布封面：make_covers.py 封面程序 工作目录 输出目录 [封面名…]
封面程序由 make cover 编译得到。每张先按两倍尺寸渲染，再缩到发布尺寸，边缘更干净；输出已存在时不覆盖"""

import subprocess
import sys
from pathlib import Path
from PIL import Image

logPrefix = "[封面 发布封面]"
src = Path(__file__).resolve().parents[1] / "src"
prog, work, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
work.mkdir(parents=True, exist_ok=True)
out.mkdir(parents=True, exist_ok=True)

# 场景名 → 发布尺寸、文件名（4:3 由抖音横封面和哔哩哔哩首页共用）
COVERS = {
    "cover_xhs": ((1242, 1656), ["xiaohongshu-3x4"]),
    "cover_dy916": ((1080, 1920), ["douyin-9x16"]),
    "cover_dy34": ((1080, 1440), ["douyin-3x4"]),
    "cover_43": ((1440, 1080), ["douyin-bilibili-4x3"]),
    "cover_169": ((1920, 1080), ["bilibili-16x9"]),
}
for name in sys.argv[4:] or COVERS:
    (w, h), files = COVERS[name]
    todo = [out / f"{n}.jpg" for n in files if not (out / f"{n}.jpg").exists()]
    if not todo:
        print(logPrefix, name, "已有，跳过")
        continue

    # 串行渲染，一次只开一个程序
    r = subprocess.run([prog, str(src), name, str(w * 2), str(h * 2), "still", str(work / name), "1"], capture_output=True, text=True)
    png = work / f"{name}_1.png"
    if r.returncode or not png.exists():
        raise SystemExit(f"{logPrefix} {name} 渲染失败，返回 {r.returncode}：{r.stderr[-300:]}")

    im = Image.open(png).convert("RGB").resize((w, h), Image.LANCZOS)
    for f in todo:
        im.save(f, quality=95, subsampling=0)
        print(logPrefix, name, f.name, f"{f.stat().st_size / 2**20:.2f} MB")

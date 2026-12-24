# /// script
# requires-python = ">=3.12"
# dependencies = ["pillow","numpy","scipy"]
# ///
"""把片名三个字转成距离场，供渲染器做成立体笔触字。"""

import numpy as np
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import distance_transform_edt as edt

root = Path(__file__).resolve().parents[1]
font = ImageFont.truetype(str(root / "assets/fonts/LXGWWenKai-Medium.ttf"), 400)
N = 480
with open(root / "src/title.bin", "wb") as f:
    for ch in "丑小鸭":
        im = Image.new("L", (N, N), 0)
        ImageDraw.Draw(im).text((N // 2, N // 2), ch, font=font, fill=255, anchor="mm")
        a = np.array(im) > 127
        d = (edt(~a) - edt(a)) / N
        f.write(d[::4, ::4].astype(np.float32).tobytes())

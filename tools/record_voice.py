# /// script
# requires-python = ">=3.12"
# dependencies = ["requests"]
# ///
"""重新录制旁白：record_voice.py 输出目录 [组名…]
同一组一次合成，保证语气连贯；句间插入停顿，方便后面按句切开。每次合成的语气和时长都会略有不同，成片用的录音在 assets/voice/"""

import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import minimax

root = Path(__file__).resolve().parents[1]
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
only = sys.argv[2:]


def record(group):
    name = group["组"]
    logPrefix = f"[record 旁白录制][组={name}]"
    wav = out / f"{name}.wav"
    if wav.exists():
        return print(logPrefix, "已有录音，跳过", flush=True)
    info = minimax.speak("<#1.2#>".join(group["句"]), wav, speed=0.86)
    print(logPrefix, info["audio_length"] / 1000, "秒，计费字符", info["usage_characters"], flush=True)


groups = [g for g in json.loads((root / "assets/script.json").read_text()) if not only or g["组"] in only]
with ThreadPoolExecutor(4) as ex:
    list(ex.map(record, groups))

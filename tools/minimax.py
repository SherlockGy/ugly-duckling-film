# /// script
# requires-python = ">=3.12"
# dependencies = ["requests"]
# ///
"""MiniMax 语音合成接口的最小客户端"""

import json
import os
from pathlib import Path
import requests

BASE = "https://api.minimaxi.com"
VOICE = "Chinese (Mandarin)_Gentle_Senior"  # 系统音色：温柔学姐


def api_key() -> str:
    """密钥只从环境变量读取，不写入任何文件"""
    key = os.environ.get("MINIMAX_API_KEY", "").strip()
    if key:
        return key
    raise SystemExit("[minimax 接口] 请先设置环境变量 MINIMAX_API_KEY")


def post(path: str, body: dict, timeout=600) -> dict:
    r = requests.post(BASE + path, headers={"Authorization": f"Bearer {api_key()}"}, json=body, timeout=timeout)
    d = r.json()
    code = d.get("base_resp", {}).get("status_code", 0)
    if r.status_code != 200 or code != 0:
        raise RuntimeError(f"HTTP {r.status_code} {json.dumps(d, ensure_ascii=False)[:400]}")
    return d


def speak(text: str, out: Path, speed=0.86, pitch=0, emotion=None, tones=None) -> dict:
    """合成一句旁白，保存 wav 与字级时间戳。"""
    vs = {"voice_id": VOICE, "speed": speed, "vol": 1.0, "pitch": pitch}
    if emotion:
        vs["emotion"] = emotion
    body = {
        "model": "speech-2.8-hd",
        "text": text,
        "voice_setting": vs,
        "language_boost": "Chinese",
        "audio_setting": {"sample_rate": 44100, "format": "wav", "channel": 1},
        "subtitle_enable": True,
        "subtitle_type": "word",
    }
    if tones:
        body["pronunciation_dict"] = {"tone": tones}
    d = post("/v1/t2a_v2", body)
    out.write_bytes(bytes.fromhex(d["data"]["audio"]))
    url = d["data"].get("subtitle_file")
    if url:
        out.with_suffix(".words.json").write_text(requests.get(url, timeout=60).text)
    return d["extra_info"]

"""Draft voice of a screenplay, made on this machine: voice.py SCREENPLAY FOLDER PACE."""
import os
import re
import sys
import wave
from pathlib import Path

import numpy as np
import torch
from kokoro import KPipeline

torch.set_num_threads(3)
torch.set_num_interop_threads(1)

screenplay, folder, pace = sys.argv[1:]
folder = Path(folder)
shots = re.findall(r"^## \d\d · (\w+) · .*?^> ([^\n]+)$", Path(screenplay).read_text(), re.M | re.S)
assert [name for name, _ in shots] and len(shots) == 25
pipeline = KPipeline(lang_code="a", repo_id="hexgrad/Kokoro-82M", device="cpu")
selected = os.environ.get("VOICE_SHOTS", "").split()
# Lead is the metal, pronounced like “led”. Keep the product spelling in the screenplay.
PRODUCT_NAME = re.compile(r"\bleadline\b", re.IGNORECASE)
for name, line in shots:
    if selected and name not in selected:
        continue
    line = line.splitlines()[0]
    sentences = [re.findall(r"[\w]+(?:['’-][\w]+)*", part) for part in re.split(r"[.?!]", line) if part.strip()]
    assert all(len(words) <= 13 for words in sentences), (name, sentences)
    parts = [result.audio.numpy() for result in pipeline(PRODUCT_NAME.sub("led line", line), voice="af_heart", speed=float(pace))]
    audio = np.concatenate(parts)
    pcm = np.rint(np.clip(audio, -1, 0.99996) * 32768).astype("<i2")
    with wave.open(str(folder / f"{name}.wav"), "wb") as stream:
        stream.setparams((1, 2, 24000, 0, "NONE", "not compressed"))
        stream.writeframes(pcm.tobytes())
    print(name, len(pcm) / 24000, flush=True)

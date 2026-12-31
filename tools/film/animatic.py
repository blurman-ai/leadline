#!/usr/bin/env python3
"""Edit the accepted #259 stills to numbered-by-shot local voice clips."""

import argparse
import json
import math
import shutil
import subprocess
import tempfile
import wave
from pathlib import Path

from style import C, PLACE

FPS = 30
WIDTH, HEIGHT = 1920, 1080
RATE = 24_000
SAMPLES_PER_FRAME = RATE // FPS
LEAD = 9
TAIL = 11
BRIDGE = 32
BRIDGE_KIND = {
    "k1": "push", "lead": "wipe", "f2a": "dissolve", "f2b": "dissolve", "wat": "water",
    "f3b": "dissolve", "cut": "section", "met": "dissolve",
    "f1": "dissolve", "f4": "dissolve",
}
SHOTS = (
    "f0", "k1", "lead", "f2a", "f2b", "el", "p1", "l6", "p2", "head", "p8",
    "bay", "wat", "f3a", "f3b", "cut", "met", "f1", "f4", "f5b", "f5", "f6",
    "get", "cr",
)
ROOT = Path(__file__).resolve().parents[2]


def ffmpeg(*args, capture=False, level="error"):
    return subprocess.run(
        ["ffmpeg", "-nostdin", "-hide_banner", "-loglevel", level, "-y", *map(str, args)],
        check=True, capture_output=capture,
    )


def normalized_voice(path, samples):
    report = ffmpeg(
        "-threads", 1, "-i", path, "-filter_threads", 1,
        "-af", "loudnorm=I=-18:TP=-2:LRA=7:print_format=json",
        "-f", "null", "-", capture=True, level="info",
    ).stderr.decode()
    measures, _ = json.JSONDecoder().raw_decode(report[report.rindex("{"):])
    integrated = float(measures["input_i"])
    if not math.isfinite(integrated):
        raise ValueError(f"No audible narration in {path}")

    gain = -18 - integrated
    # Oversample the limiter to catch intersample peaks and leave AAC headroom.
    level = (
        f"aresample=96000,volume={gain}dB,"
        "alimiter=limit=0.70795:attack=3:release=40:level=false:latency=true,"
        f"aresample={RATE}"
    )
    pcm = ffmpeg(
        "-threads", 1, "-i", path, "-filter_threads", 1, "-af", level,
        "-f", "s16le", "-", capture=True,
    ).stdout
    if len(pcm) != samples * 2:
        raise ValueError(f"Normalization changed the sample count in {path}")
    return pcm


def write_narration(voice, output):
    """Return the edit in video frames, on the same sample clock as the WAV."""
    timeline = []
    start = 0
    with wave.open(str(output), "wb") as narration:
        narration.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        for index, shot in enumerate(SHOTS):
            clip = voice / f"{shot}.wav"
            with wave.open(str(clip), "rb") as source:
                if (source.getnchannels(), source.getsampwidth(), source.getframerate()) != (1, 2, RATE):
                    raise ValueError(f"Expected mono 16-bit PCM at {RATE} Hz in {clip}")
                samples = source.getnframes()
            spoken = (samples + SAMPLES_PER_FRAME - 1) // SAMPLES_PER_FRAME
            bridge = BRIDGE_KIND.get(shot)
            lead = BRIDGE - 14 if bridge else LEAD  # the voice enters half way through a bridge
            next_shot = SHOTS[index + 1] if index + 1 < len(SHOTS) else None
            tail = 2 if next_shot in BRIDGE_KIND else TAIL
            if bridge == "wipe":
                # Start the lead-in during the wipe. The title appears before its name is spoken.
                lead = BRIDGE - 7
                tail += 8
            frames = lead + spoken + tail
            narration.writeframes(bytes(2 * lead * SAMPLES_PER_FRAME))
            narration.writeframes(normalized_voice(clip, samples))
            narration.writeframes(bytes(2 * ((spoken + tail) * SAMPLES_PER_FRAME - samples)))
            timeline.append({
                "shot": shot, "start_frame": start, "frames": frames,
                "voice_start_sample": (start + lead) * SAMPLES_PER_FRAME,
                "voice_samples": samples, "bridge": bridge,
                "bridge_frames": BRIDGE if bridge else 0,
            })
            start += frames
    return timeline


def push_filter(previous, target):
    """Push into the marker's position on the wide Cooper River plan."""
    look_x, look_y, distance, azimuth, _ = PLACE["cooperport"]["cam"]["PLAN"]
    angle = math.radians(azimuth)
    east, north = 2100 - look_x, 5305 - look_y
    scale = 1 / (distance * 720)
    x = 0.5 + scale * (east * math.cos(angle) - north * math.sin(angle))
    y = 0.5 - scale * (east * math.sin(angle) + north * math.cos(angle)) * WIDTH / HEIGHT
    progress = f"on/{BRIDGE - 1}"
    return (
        f"{previous}trim=end_frame=1,scale=3840:2160,"
        f"zoompan=z='1+0.85*{progress}':x='iw*{x:.6f}*(1-1/zoom)':"
        f"y='ih*{y:.6f}*(1-1/zoom)':d={BRIDGE}:s={WIDTH}x{HEIGHT}:fps={FPS},"
        f"format=yuv444p{target}"
    )


def edit_filters(timeline):
    filters = []
    for index, row in enumerate(timeline):
        source, result = f"[image{index}]", f"[shot{index}]"
        frames, kind = row["frames"], row["bridge"]
        if kind is None:
            filters.append(f"{source}trim=end_frame={frames}{result}")
            continue

        outgoing, target = f"[prev{index}]", f"[in{index}]"
        fade = BRIDGE
        offset = 0
        transition = "fade"
        if kind == "section":
            target = "[section]"
            fade = 10
        if kind == "water":
            outgoing = "[datum]"
        elif kind == "push":
            filters.append(push_filter(outgoing, "[push]"))
            outgoing = "[push]"
            fade = 12
            offset = BRIDGE - fade
        elif kind == "wipe":
            # Reveal the computed half from the right. Keep the moving edge visible.
            edge = "W*(1+P)/2"
            transition = (
                "custom:expr='if(gte(X," + edge + "),B,"
                "if(gte(X," + edge + "-2),if(eq(PLANE,0),(A+235)/2,A),A))'"
            )
        filters.append(
            f"{outgoing}{target}xfade=transition={transition}:duration={fade / FPS}:offset={offset / FPS},"
            f"trim=end_frame={BRIDGE},setpts=PTS-STARTPTS[bridge{index}]"
        )
        filters.append(f"{source}trim=end_frame={frames - BRIDGE}[still{index}]")
        filters.append(f"[bridge{index}][still{index}]concat=n=2:v=1:a=0{result}")

    shots = "".join(f"[shot{i}]" for i in range(len(timeline)))
    filters.append(f"{shots}concat=n={len(timeline)}:v=1:a=0,settb=1/{FPS},setpts=N[edit]")
    return filters


def add_image(inputs, prepare, path, *labels):
    index = len(prepare)
    inputs.extend(("-threads", "1", "-framerate", str(FPS), "-i", str(path)))
    chain = (
        f"[{index}:v]setsar=1,scale={WIDTH}:{HEIGHT}:out_color_matrix=bt709,"
        "format=yuv444p,loop=loop=-1:size=1:start=0"
    )
    if len(labels) == 2:
        chain += ",split"
    prepare.append(chain + "".join(f"[{label}]" for label in labels))


def section_mark(work, output):
    from PIL import Image, ImageDraw

    marks = json.loads((work / "bridges/section.json").read_text())["mark"]
    ordered = [marks[f"p{index}"] for index in range(len(marks))]
    if len(ordered) < 2 or any(depth is None for _, _, depth in ordered):
        raise ValueError("The section path must project onto the seabed")
    points = [(x, y) for x, y, _ in ordered]
    with Image.open(work / "titled/out/f3b.png") as source:
        image = source.convert("RGB")
    draw = ImageDraw.Draw(image)
    draw.line(points, fill=C["shade"], width=11, joint="curve")
    draw.line(points, fill=C["text"], width=5, joint="curve")
    for x, y in (points[0], points[-1]):
        draw.ellipse((x - 8, y - 8, x + 8, y + 8), fill=C["text"], outline=C["shade"], width=3)
    image.save(output)


def encode(work, narration, timeline, output, marked):
    inputs, prepare = [], []
    for index, row in enumerate(timeline):
        labels = [f"image{index}"]
        if index + 1 < len(timeline) and timeline[index + 1]["bridge"] == "section":
            labels.append(f"prev{index + 1}")
        add_image(inputs, prepare, work / "titled/out" / f"{row['shot']}.png", *labels)

    # Dissolve picture plates before showing the incoming title and quote.
    plates = work / "titled/plates"
    for index, row in enumerate(timeline):
        if row["bridge"] in (None, "section"):
            continue
        add_image(inputs, prepare, plates / f"{row['shot']}.png", f"in{index}")
        if row["bridge"] != "water":
            previous = timeline[index - 1]["shot"]
            add_image(inputs, prepare, plates / f"{previous}.png", f"prev{index}")

    add_image(inputs, prepare, work / "bridges/water-at-datum.png", "datum")
    add_image(inputs, prepare, marked, "section")
    ffmpeg(
        *inputs, "-i", narration, "-filter_complex_threads", 2,
        "-filter_complex", ";".join(prepare + edit_filters(timeline)),
        "-map", "[edit]", "-map", f"{len(prepare)}:a:0",
        "-c:v", "libx264", "-threads:v", 4, "-preset", "fast", "-crf", 18,
        "-maxrate", "1400k", "-bufsize", "2800k", "-pix_fmt", "yuv420p",
        "-r", FPS, "-color_primaries", "bt709", "-color_trc", "bt709", "-colorspace", "bt709",
        "-c:a", "aac", "-b:a", "128k", "-movflags", "+faststart", output,
    )

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", type=Path, default=ROOT / "data/film259_style/animatic")
    parser.add_argument("--output", type=Path, default=ROOT / "gates/259_film/animatic_navigation.mp4")
    parser.add_argument("--scratch", type=Path, default=Path("/tmp/claude-1000"))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="animatic-", dir=args.scratch) as directory:
        temp = Path(directory)
        narration, movie = temp / "narration.wav", temp / "animatic.mp4"
        marked = temp / "section-mark.png"
        section_mark(args.work, marked)
        timeline = write_narration(args.work / "voice", narration)
        encode(args.work, narration, timeline, movie, marked)
        shutil.move(movie, args.output)
        shutil.move(narration, args.work / "narration.wav")
        (args.work / "timeline.json").write_text(json.dumps(timeline, indent=2) + "\n")
    print(f"{args.output} ({sum(row['frames'] for row in timeline) / FPS:.3f} s)")


if __name__ == "__main__":
    main()

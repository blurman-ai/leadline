"""Render the #259 timeline in independently resumable shots."""
import argparse
import csv
import json
import math
import subprocess
from functools import cached_property
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

from animatic import FPS, HEIGHT, WIDTH, section_mark
from card import CARD, bend_ring, confidence_scale, numbers, shade
from style import C, FONT, PLACE

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "data/film259_style"
SCENE_STEPS = {"el": 60, "wat": 60, "f5": 60}


def ease(t):
    t = max(0.0, min(1.0, t))
    return t*t*(3 - 2*t)


# Seconds after narration enters. Each cue marks the word or clause that names the action.
CUES = {
    "f0": (0.3, 4.25), "lead": (1.70, 1.25), "f2a": (8.67, 1.55), "el": (6.12, 2.57),
    "p1": (4.34, 1.8), "l6": (1.38, 2.3), "p2": (0.62, 3.6), "head": (2.76, 3.38),
    "p8": (3.18, 2.2), "bay": (3.85, 1.45), "wat": (0.48, 2.0), "f3a": (5.90, 1.12),
    "cut": (3.80, 1.65), "met": (0.0, 4.35), "f1": (9.17, 2.1),
    "f5b": (2.15, 4.1), "f5": (1.23, 2.0), "f6": (5.22, 3.0),
}
LOCKED = {"f2b": 3.50, "f3b": 1.77, "f4": 0.71}
PRODUCT_CUES = (3.64, 5.73, 6.73, 9.96)
SIZE = (WIDTH, HEIGHT)


def load(path):
    with Image.open(path) as original:
        return original.convert("RGB")


def mask_difference(first, second):
    return ImageChops.difference(first, second).convert("L").point(lambda value: 255 if value else 0)


def overlay(image, pixels, mask):
    image.paste(pixels, (0, 0), mask)
    return image


def blend(first, second, t):
    return Image.blend(first, second, ease(t))


def spotlight(image, mask, level):
    if level == 0:
        return image
    light = Image.new("RGB", SIZE, C["shore"])
    return Image.composite(light, image, mask.point(lambda v: round(v * level)))


def picture_mask(image, rectangle, color, *, profile=False):
    """Isolate the existing white profile or colored plotted feature."""
    x, y, u, v = rectangle
    values = np.array(image.crop(rectangle), dtype=np.int16)
    wanted = np.array(Image.new("RGB", (1, 1), C[color]).getpixel((0, 0)))
    distance = np.max(np.abs(values - wanted), axis=2)
    tolerance = 68 if color == "iso" else 36
    alpha = np.clip((tolerance-distance)*10, 0, 255).astype("uint8")
    if color in ("without", "axis"):
        # AgX lightens the painted red and orange curves. Isolate their hue,
        # including antialiasing, while keeping the yellower chart marks out.
        r, g, b = values.transpose((2, 0, 1))
        warm = (r > 205) & (r-g > 32) & (r-b > 35) & (g-b < 70)
        alpha = np.where(warm, 255, 0).astype("uint8")
    if profile:
        # Keep only the white stroke at the water/seabed edge, excluding white lettering.
        water = (values[:, :, 2]-values[:, :, 0] > 24) | (values[:, :, 1]-values[:, :, 0] > 24)
        bed = values[:, :, 0]-values[:, :, 2] > 15
        alpha[10:-10] *= water[:-20] & bed[20:]
        alpha[:10] = alpha[-10:] = 0
    mask = Image.new("L", SIZE)
    mask.paste(Image.fromarray(alpha), (x, y))
    return mask.filter(ImageFilter.MaxFilter(11 if profile else 5)).filter(ImageFilter.GaussianBlur(1.4))


def sweep_mask(image, mask, rectangle, t):
    x, y, u, v = rectangle
    center = round(x + t*(u-x))
    part = Image.new("L", SIZE)
    a, b = max(x, center-110), min(u, center+110)
    if a < b:
        part.paste(mask.crop((a, y, b, v)), (a, y))
    return spotlight(image, part.filter(ImageFilter.GaussianBlur(4)), 0.55*math.sin(math.pi*t))


def report_xy(path, track_id=None):
    with path.open() as rows:
        return np.array([(float(r["x"]), float(r["y"])) for r in csv.DictReader(rows)
                         if track_id is None or r["track_id"] == track_id])


def track_to(points, gap):
    # End on the AIS leg nearest the start of the first break, even between reports.
    legs = np.diff(points, axis=0)
    lengths = np.sum(legs**2, axis=1)
    fraction = np.divide(np.sum((gap-points[:-1])*legs, axis=1), lengths,
                         out=np.zeros(len(legs)), where=lengths > 0)
    nearest = points[:-1] + np.clip(fraction, 0, 1)[:, None]*legs
    end = np.linalg.norm(gap-nearest, axis=1).argmin()
    return np.vstack((points[:end+1], nearest[end]))


def project(points, place, camera, z=0):
    x, y, distance, azimuth, elevation = PLACE[place]["cam"][camera]
    angle, tilt = map(math.radians, (azimuth, elevation))
    right = np.array([math.cos(angle), -math.sin(angle), 0])
    back = np.array([-math.sin(angle)*math.cos(tilt), -math.cos(angle)*math.cos(tilt), math.sin(tilt)])
    up = np.cross(back, right)
    world = np.c_[(points - (x, y))/1000, np.full(len(points), z)]
    factor = WIDTH * 50 / 36 / (distance - world @ back)
    return np.c_[WIDTH/2 + factor*(world @ right), HEIGHT/2 - factor*(world @ up)]


def trace(image, path, t):
    d = np.r_[0., np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
    progress = ease(min(1, t/0.72))
    offset = d[-1]*progress
    point = np.array([np.interp(offset, d, path[:, axis]) for axis in range(2)])
    visible = [tuple(p) for p in path[d < offset]] + [tuple(point)]
    alpha = round(230 * ease(min(1, t/0.08)) * (1-ease(max(0, (t-0.88)/0.12))))
    layer = Image.new("RGBA", SIZE)
    draw = ImageDraw.Draw(layer)
    color = (*Image.new("RGB", (1, 1), C["track"]).getpixel((0, 0)), alpha)
    draw.line(visible, fill=color, width=5, joint="curve")
    x, y = point
    draw.ellipse((x-8, y-8, x+8, y+8), fill=color, outline=(*Image.new("RGB", (1, 1), C["shore"]).getpixel((0, 0)), alpha), width=2)
    return Image.alpha_composite(image.convert("RGBA"), layer).convert("RGB")


def section_marks(path):
    data = json.loads(path.read_text())
    return [points for color, points in data["strokes"] if color in ("steep", "gentle")]


def chart_dots(image, metadata, radius=6):
    draw = ImageDraw.Draw(image)
    data = json.loads(metadata.read_text())
    for x, y, _ in data["soundings"]:
        draw.ellipse((x-radius, y-radius, x+radius, y+radius),
                     fill=C["charted"], outline=C["ink"], width=1 if radius < 4 else 2)
    return image


def method_tiles(still, second):
    image = still.copy()
    draw = ImageDraw.Draw(image)
    for i in range(15):
        x, y = 75+(i%5)*358, 132+(i//5)*310
        progress = ease((second - i*0.27)/0.18)
        edge = round(338*progress)
        if edge < 338:
            draw.rectangle((x+edge, y, x+337, y+210), fill=C["table"])
        if progress < 0.60:
            draw.rectangle((x, y+210, x+337, y+289), fill=C["table"])
    return image


def product_tiles(still, second):
    image = still.copy()
    draw = ImageDraw.Draw(image)
    for i, start in enumerate(PRODUCT_CUES):
        x, y = 70+i%2*908, 125+i//2*466
        progress = ease((second-start)/0.34)
        edge = round(872*progress)
        if edge < 872:
            draw.rectangle((x+edge, y, x+871, y+393), fill=C["table"])
        if second < start:
            draw.rectangle((x, y+400, x+871, y+453), fill=C["table"])
    return image


class Film:
    def __init__(self, animatic, assets, phase):
        self.animatic, self.assets, self.phase = animatic, assets, phase
        self.timeline = json.loads((animatic/"timeline.json").read_text())
        self.cards = animatic/"titled"
        self.still = {r["shot"]: load(self.cards/"out"/(r["shot"]+".png")) for r in self.timeline}
        self.plates = {r["shot"]: load(self.cards/"plates"/(r["shot"]+".png")) for r in self.timeline}
        self.type_masks = {key: mask_difference(self.still[key], plate) for key, plate in self.plates.items()}
        self.water_labels = None
        if (assets/"water-labels.png").is_file():
            with Image.open(assets/"water-labels.png") as labels:
                self.water_labels = labels.convert("RGBA")

    @cached_property
    def tracks(self):
        source = SOURCE/"v317/ais"
        port = report_xy(source/"cooperport_tracks.csv")
        favorite = report_xy(source/"favorite_tracks.csv", PLACE["favorite"]["track"][0])
        first = json.loads((SOURCE/"new/port/cooperport.go.json").read_text())["chart"]["breaks"][0]["at"][0]
        return {
            "f0": project(track_to(port, first), "cooperport", "PLAN", .03+.052*.26),
            "f6": project(port, "cooperport", "PAIR", .03) + (0, 264),
            "f2a": project(favorite, "favorite", "OBLIQUE", .09),
        }

    @cached_property
    def accents(self):
        boxes = {
            "p1": ((560, 390, 1775, 970), "text"), "l6": ((530, 460, 1490, 970), "text"),
            "p2": ((470, 410, 1875, 940), "text"), "cut": ((540, 470, 1700, 970), "text"),
            "p8": ((375, 270, 790, 625), "without"),
            "bay": ((500, 520, 1850, 975), "axis"),
            "f3a": ((1010, 350, 1910, 760), "iso"),
            "f5b": ((260, 225, 1165, 990), "gap"),
            "hops": ((500, 225, 1170, 1030), "go"),
        }
        return {
            key: (picture_mask(self.still["f5b" if key == "hops" else key], box, color,
                               profile=key in {"p1", "l6", "p2", "cut"}), box)
            for key, (box, color) in boxes.items()
        }

    @cached_property
    def rulers(self):
        return section_marks(self.cards/"sb/head.json")

    def titles(self, shot, picture):
        return overlay(picture, self.still[shot], self.type_masks[shot])

    @cached_property
    def backgrounds(self):
        shots = ("k1", "f2a", "f2b", "f3a", "f3b", "f1", "f4")
        base = {shot: load(self.cards/"sb"/f"{shot}.png") for shot in shots}
        plan = load(self.cards/"sb/product-plan.png")
        base["lead"] = base["k1"].copy()
        base["lead"].paste(plan.crop((WIDTH//2, 0, WIDTH, HEIGHT)), (WIDTH//2, 0))
        base["f1-return"] = load(self.cards/"sb/product-bed.png")
        return base

    @cached_property
    def chart_labels(self):
        layers = {}
        for shot, place, *_ in CARD:
            if shot not in LOCKED:
                continue
            layer = Image.new("RGBA", SIZE)
            draw = ImageDraw.Draw(layer)
            metadata = json.loads((self.cards/"sb"/f"{shot}.json").read_text())
            marks = numbers(draw, shot, place, metadata)
            if "bend" in marks:
                bend_ring(draw, *marks["bend"][:2])
            layers[shot] = layer
        return layers

    @cached_property
    def bridge_maps(self):
        metadata_source = {"k1": "k1", "lead": "k1", "f2a": "f2a", "f1-return": "f1"}
        return {
            key: chart_dots(self.backgrounds[key].copy(), self.cards/"sb"/f"{shot}.json")
            for key, shot in metadata_source.items()
        }

    def intro(self, shot, previous, t):
        if previous is None:
            return self.still[shot]
        if shot == "k1":
            p = ease(t)
            scale = 1 + 1.16*p
            point = project(np.array([[2100, 5305]]), "cooperport", "PLAN")[0]
            bend = np.array(self.bend[:2])
            destination = (1-p)*point + p*bend
            u, v = point - destination/scale
            crop = self.push_plate.transform(
                SIZE, Image.Transform.AFFINE, (1/scale, 0, u, 0, 1/scale, v),
                Image.Resampling.BICUBIC,
            )
            shade(crop, 40, 230, .72)
            target = self.bridge_maps[shot].copy()
            shade(target, 40, 230, .72)
            return blend(crop, target, max(0, (t-.54)/.46))
        if shot == "f1":
            return blend(self.plates[previous], self.bridge_maps["f1-return"], t)
        if shot == "met":
            incoming = Image.new("RGB", SIZE, C["table"])
            return blend(self.plates[previous], incoming, t)
        if shot == "f2a":
            picture = blend(self.bridge_maps[previous], self.bridge_maps[shot], t)
            shade(picture, 40, 230, .72)
            return picture
        if shot == "cut":
            if t <= .50:
                return self.still[previous]
            return blend(self.still[previous], self.section_trace, (t-.50)/.40)
        return self.still[shot]

    def physical(self, shot, t):
        progress = min(1, max(0, (t-.14)/.78)) if shot == "el" else t
        index = round(progress*(SCENE_STEPS[shot]-1))
        if self.phase == "draft" and index != SCENE_STEPS[shot]-1:
            index -= index % 6
        position = self.assets/self.phase/shot/f"{index:03}.png"
        frame = load(position).resize(SIZE, Image.Resampling.LANCZOS)
        if shot == "el":
            composed = self.still[shot].copy()
            # Only the right-hand tableau changes. The quote, labels and left panel stay.
            area = (985, 190, WIDTH, 986)
            crop = frame.crop(area)
            if t < .14:
                crop = blend(self.folded.crop(area), crop, t/.14)
            composed.paste(crop, area[:2], self.sheet_panel_mask)
            if t >= .92:
                composed = blend(composed, self.still[shot], (t-.92)/.08)
            return composed
        if shot == "wat":
            if self.water_labels is not None:
                frame.paste(self.water_labels, (0,0), self.water_labels)
            shade(frame, 40, 230, .72)
            return self.titles(shot, frame)
        sky = frame.crop((0,0,WIDTH,1)).resize((WIDTH,110))
        content = frame.crop((0,0,WIDTH,HEIGHT-110))
        frame.paste(content,(0,110))
        frame.paste(sky,(0,0))
        return self.titles(shot, frame)

    @cached_property
    def sheet_panel_mask(self):
        width, height = WIDTH-985, 986-190
        mask = Image.new("L", (width, height))
        draw = ImageDraw.Draw(mask)
        draw.rectangle((12, 12, width-1, height-12), fill=255)
        mask = mask.filter(ImageFilter.GaussianBlur(5))
        label = ImageFont.truetype(FONT.format("Bold"), 30).getlength("Elastic sheet")
        ImageDraw.Draw(mask).rounded_rectangle((1400-985, 890-190, 1444+label-985, 940-190),
                                               radius=25, fill=0)
        return mask

    @cached_property
    def folded(self):
        return load(self.assets/self.phase/"el/folded.png").resize(SIZE, Image.Resampling.LANCZOS)

    @cached_property
    def start_water(self):
        return self.physical("wat", 0)

    @cached_property
    def bend(self):
        return json.loads((self.cards/"sb/k1.json").read_text())["mark"]["bend"]

    @cached_property
    def push_plate(self):
        path = self.assets/self.phase/"push/plate.png"
        image = load(path).resize(SIZE, Image.Resampling.LANCZOS)
        return chart_dots(image, path.with_suffix(".json"), PLACE["cooperport"]["dot"])

    @cached_property
    def section_trace(self):
        path = self.assets/"section-trace.png"
        if not path.exists():
            section_mark(self.animatic, path)
        return load(path)

    @cached_property
    def support_key(self):
        layer = Image.new("RGBA", SIZE)
        confidence_scale(ImageDraw.Draw(layer))
        return layer

    def frame(self, row, i, index):
        shot = row["shot"]
        still = self.still[shot]
        intro = row["bridge_frames"]
        time = i/FPS - (row["voice_start_sample"]/24_000 - row["start_frame"]/FPS)
        if shot in LOCKED:
            previous = self.timeline[index-1]["shot"]
            progress = (time-LOCKED[shot])/1.07
            if progress < 1:
                picture = blend(self.backgrounds[previous], self.backgrounds[shot], progress)
                labels = self.chart_labels[shot]
                picture.paste(labels, (0, 0), labels)
                shade(picture, 40, 230, .72)
                if shot == "f4":
                    picture = picture.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
                    shade(picture, 30, 170, .75)
                    picture = picture.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
                    picture.paste(self.support_key, (0, 0), self.support_key)
                return self.titles(shot, picture)
        elif shot != "lead" and i < intro and shot != "wat":
            return self.intro(shot, self.timeline[index-1]["shot"], i/intro)
        if shot == "met" and time < 4.82:
            return method_tiles(still, max(0, time-.47))
        if shot == "get" and time < PRODUCT_CUES[-1] + .34:
            return product_tiles(still, max(0,time))
        if shot not in CUES:
            return still
        at, length = CUES[shot]
        t = (time-at)/length
        if shot == "lead" and t < 1:
            # Keep the original chart and a separately composed title throughout the wipe.
            base = self.plates[shot].copy()
            edge = round(WIDTH*(1-ease(t)/2))
            if edge > WIDTH//2:
                area = (WIDTH//2, 0, edge, HEIGHT)
                base.paste(self.plates["k1"].crop(area), area[:2])
                if edge < WIDTH:
                    ImageDraw.Draw(base).line((edge,205,edge,HEIGHT),fill=C["text2"],width=2)
            return self.titles(shot, base)
        if t >= 1:
            return still
        if shot == "el" and t < 0:
            return self.physical(shot, 0)
        if shot == "wat" and t < 0:
            return self.start_water
        if shot == "f5" and t < 0:
            return self.physical(shot, 0)
        if shot == "f1":
            base = self.titles(shot, self.product_bed.copy())
            return blend(base, still, t)
        if t <= 0:
            return still
        if shot in SCENE_STEPS:
            return self.physical(shot, t)
        if shot in self.tracks:
            return trace(still, self.tracks[shot], t)
        if shot == "head":
            draw = ImageDraw.Draw(image := still.copy())
            part = min(int(2*t), 1)
            progress = 2*t - part
            radius = round(8*math.sin(math.pi*progress))
            points = np.array(self.rulers[part])
            x, y = points[round(ease(progress)*(len(points)-1))]
            draw.ellipse((x-radius,y-radius,x+radius,y+radius),fill=C["shore"])
            return image
        if shot == "f5b":
            second = time-at
            if second <= 1.55:
                mask, box = self.accents["f5b"]
                return sweep_mask(still, mask, box, ease(second/1.55))
            if second >= 2.0:
                mask, box = self.accents["hops"]
                return sweep_mask(still, mask, box, ease((second-2)/(length-2)))
            return still
        if shot in self.accents:
            mask, box = self.accents[shot]
            return sweep_mask(still, mask, box, ease(t))
        return still

    @cached_property
    def product_bed(self):
        image = load(self.cards/"sb/product-bed.png")
        draw = ImageDraw.Draw(image)
        metadata = json.loads((self.cards/"sb/f1.json").read_text())
        x, y, _ = numbers(draw, "f1", "cooper", metadata)["bend"]
        shade(image, 40, 230, .72)
        image = image.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        shade(image, 30, 170, .75)
        image = image.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        bend_ring(ImageDraw.Draw(image), x, y)
        return image


def encode_shot(film, row, index, parts):
    size = SIZE if film.phase == "final" else (WIDTH//2, HEIGHT//2)
    target = parts/f"{index+1:02}-{row['shot']}.mp4"
    if target.is_file():
        return target
    temp = target.with_suffix(".part.mp4")
    process = subprocess.Popen([
        "ffmpeg", "-nostdin", "-v", "error", "-y",
        "-f", "rawvideo", "-pixel_format", "rgb24", "-video_size", f"{size[0]}x{size[1]}",
        "-framerate", str(FPS), "-i", "-", "-filter_threads", "1",
        "-vf", "scale=out_color_matrix=bt709,format=yuv420p", "-c:v", "libx264",
        "-threads", "4", "-preset", "veryfast", "-crf", "17", "-g", "150",
        "-maxrate", "2500k", "-bufsize", "3000k", "-color_primaries", "bt709",
        "-color_trc", "bt709", "-colorspace", "bt709", "-video_track_timescale", "30000",
        "-movie_timescale", "30000",
        str(temp),
    ], stdin=subprocess.PIPE)
    rest = film.still[row["shot"]].resize(size, Image.Resampling.LANCZOS).tobytes()
    previous = None
    pixels = b""
    try:
        with process.stdin as stream:
            for index_frame in range(row["frames"]):
                image = film.frame(row, index_frame, index)
                if image is not previous:
                    pixels = rest if image is film.still[row["shot"]] else image.resize(size, Image.Resampling.LANCZOS).tobytes()
                    previous = image
                stream.write(pixels)
    finally:
        result = process.wait()
    if result:
        raise subprocess.CalledProcessError(result, process.args)
    temp.replace(target)
    print(target.name, flush=True)
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("animatic", type=Path)
    parser.add_argument("assets", type=Path)
    parser.add_argument("phase", choices=("draft", "final"))
    parser.add_argument("output", type=Path)
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--only", help="Encode and check one named shot")
    selection.add_argument("--ready", action="store_true", help="Encode available shots without joining")
    args = parser.parse_args()
    film = Film(args.animatic.resolve(), args.assets.resolve(), args.phase)
    parts = args.assets.resolve()/args.phase/"parts"
    parts.mkdir(parents=True, exist_ok=True)
    ready = []
    for index, row in enumerate(film.timeline):
        shot = row["shot"]
        if args.only is not None and shot != args.only:
            continue
        last = SCENE_STEPS.get(shot)
        if args.ready:
            if shot == "k1" and not (film.assets/film.phase/"push/plate.png").exists():
                continue
            if last and not (film.assets/film.phase/shot/f"{last-1:03}.png").exists():
                continue
        ready.append(encode_shot(film, row, index, parts))
    if not ready:
        raise ValueError(f"Unknown shot {args.only}")
    if args.only or args.ready:
        return
    manifest = parts/"sequence.txt"
    manifest.write_text("".join(
        f"file '{part.name}'\nduration {row['frames']/FPS:.9f}\n"
        for part, row in zip(ready, film.timeline, strict=True)
    ))
    temp = args.output.with_suffix(".part.mp4")
    subprocess.run([
        "ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i",
        str(manifest), "-threads", "1", "-i", str(args.animatic/"narration.wav"),
        "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-c:a", "aac", "-b:a", "128k",
        "-movie_timescale", "30000", "-movflags", "+faststart", str(temp),
    ], check=True)
    temp.replace(args.output)
    print(args.output, args.output.stat().st_size, flush=True)


if __name__ == "__main__":
    main()

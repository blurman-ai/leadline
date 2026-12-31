"""Anchor the picture changes to the recorded narration."""
import json
import re
import sys
import wave
from pathlib import Path

# A negative offset starts the drawing just before the named word.
# Zero-length entries are label changes rather than animated drawings.
CUES = {
    "f0": [("berth", "loaded and ready", .8, 0), ("first", "cuts its way", .86, -.08),
           ("second", "two places yet", .80, -.10),
           ("ship", "yet that day", 2.45, .08), ("question", "how deep", .80, 0)],
    "k1": [("camera", "stop at one", 1.07, -.24), ("lines", "lines and a few", .8, -.16),
           ("soundings", "soundings between them", .8, .12),
           ("between", "between them it says nothing", .85, 0)],
    "lead": [("layer", "layer for your chart", 1.1, 0),
             ("constraints", "every line and every sounding", 1.05, 0),
             ("between", "adds what lies between", 1.24, 0)],
    "f2a": [("place", "look at alaska", 0, 0), ("red", "red closes", 1.10, 0),
            ("depth", "18 feet so the check", .8, 0),
            ("ship", "cruise ship went", 1.55, -.15)],
    "f2b": [("soundings", "reads the soundings", 1.4, 0),
            ("depths", "show deep water", .84, 0),
            ("bed", "build the bottom", 2.25, 0),
            ("question", "between two soundings", .8, -.20)],
    "el": [("flat", "flat triangles they fold", 1.05, 0), ("fold", "fold where nobody", .8, 0),
           ("sheet", "an elastic sheet", 2.14, 0),
           ("points", "same points but the seabed", .8, 0),
           ("laws", "laws and lead line", .84, 0)],
    "p1": [("place", "bay in alaska", 0, 0), ("shelf", "edge of a shelf", .8, 0),
           ("white", "keeps going down", .83, -.19),
           ("red", "the red line drops", 1.55, 0)],
    "l6": [("red", "pit no sounding", .8, -.20),
           ("white", "so we do not draw", 1.0, -.18)],
    "p2": [("steep", "near the shore", 1.20, .06), ("level", "farther out it levels", 1.22, 0)],
    "head": [("shore", "shore gives a hint", .8, 0),
             ("headland", "off a headland", 1.53, 0), ("bay", "in a bay", 1.46, 0)],
    "p8": [("along", "runs along the shore", 1.24, 0), ("loop", "this loop which", .9, 0),
           ("away", "goes away", 1.00, -.26)],
    "bay": [("relief", "whole bay appears", .8, -.23), ("axis", "deep axis", .80, -.24),
            ("bank", "bank its pit", 0, 0), ("pit", "pit lower the water", 0, -.20)],
    "wat": [("water", "by 120 feet", 2.0, -.07)],
    "f3a": [("river", "ship is in a river", 0, 0), ("channel", "river has a channel", 1.15, 0),
            ("joins", "cut it off", .85, -.22)],
    "f3b": [("bed", "the deep water runs", 1.35, 0)],
    "cut": [("section", "cut it across", .8, 0), ("bed", "7 feet deeper", .8, -.26)],
    "met": [("tiles", "is published with an author", 4.35, .09)],
    "f1": [("bend", "back to our bend", .85, 0), ("tide", "this tide the ship", .85, 0),
           ("eighteen", "18 and the next", .8, -.09), ("thirty", "30 lead line draws", .8, -.13),
           ("white", "lead line draws the lines", 1.56, -.07),
           ("channel", "blue channel opens", 1.50, -.18)],
    "f4": [("support", "can we trust", 1.07, 0), ("green", "green lies", .8, 0),
           ("fade", "farther away the color", 1.28, 0), ("caution", "program says caution", .8, -.15)],
    "f5b": [("hand", "officer does this", .8, 0), ("cross", "cross out the shallows", 1.62, 0),
            ("hop", "hop from one deep", 1.95, 0)],
    "f5": [("tide", "same tide twice", 2.0, 0), ("chart", "a ground by the rebuilt", 2.35, 0),
           ("keel", "water under the keel", 1.03, -.08)],
    "f6": [("way", "way out again", .8, 0), ("chart", "still cut twice", .8, -.19),
           ("open", "both cuts are gone", 1.52, -.04),
           ("ship", "where the ship went", 1.35, -.27)],
    "get": [("title", "new layer on the chart", .85, 0), ("contours", "contours at your depth", .85, 0),
            ("seabed", "seabed and shows how", .81, 0), ("trust", "how far to trust", .81, 0),
            ("clearance", "where your ship has water", 1.02, 0)],
    "cr": [],
}
FPS = 30
SAMPLES_PER_FRAME = 800
# Some bridges used 0.6 s of narration pre-roll. Shorten the silent pre-roll
# where the outgoing take needs an extra hold.
LEAD_TRIM = {"f3b": 12, "cut": 5, "f5": 2, "f6": 2}


def recognizer_words(transcript):
    text, offsets = "", []
    for segment in transcript["transcription"]:
        for token in segment["tokens"]:
            if token["text"].startswith("[_"):
                continue
            text += token["text"].lower()
            offsets.extend([token["offsets"]["from"]/1000]*len(token["text"]))
    words = [(m.group(), offsets[m.start()]) for m in re.finditer(r"[a-z0-9]+", text)]
    return words


def measure(transcript, timeline):
    words = recognizer_words(transcript)
    names = [word for word, _ in words]
    result = {}
    shift = 0
    for shot in timeline:
        name = shot["shot"]
        start = shot["start_frame"]/FPS
        original_frames = shot["frames"]
        trim = LEAD_TRIM[name] if name in LEAD_TRIM else 0
        events = {}
        for key, phrase, duration, offset in CUES[name]:
            target = phrase.split()
            matches = [i for i in range(len(names)) if names[i:i+len(target)] == target
                       and start-.7 <= words[i][1] <= start+original_frames/FPS+.7]
            if len(matches) != 1:
                raise ValueError(f"{name} {phrase!r}: got {len(matches)} matches")
            word = words[matches[0]][1]
            first = max(start, round((word+offset)*FPS-trim)/FPS)
            last = first + round(duration*FPS)/FPS
            named = word-trim/FPS
            if abs(first-named) > .301:
                raise ValueError(f"{name} {phrase!r} is mistimed")
            if events and first+shift/FPS < next(reversed(events.values()))[3]-.001:
                raise ValueError(f"{name} {phrase!r} overlaps the previous drawing")
            events[key] = [phrase, round(named+shift/FPS, 3), round(first+shift/FPS, 3),
                           round(last+shift/FPS, 3)]
        result[name] = events
        end = max((round(event[3]*FPS)+21 for event in events.values()),
                  default=shot["start_frame"]+shift+original_frames)
        available = original_frames-trim
        revised_frames = max(available, end-shot["start_frame"]-shift)
        shot["original_start"] = shot["start_frame"]
        shot["original_frames"] = original_frames
        shot["trim_frames"] = trim
        shot["start_frame"] += shift
        shot["voice_start_sample"] += (shift-trim)*SAMPLES_PER_FRAME
        shot["frames"] = revised_frames
        shift += revised_frames-original_frames
    return result


if __name__ == "__main__":
    transcript, animatic, work = map(Path, sys.argv[1:])
    timeline = json.loads((animatic/"timeline.json").read_text())
    result = measure(json.loads(transcript.read_text()), timeline)
    (work/"cues.json").write_text(json.dumps(result, indent=2)+"\n")
    (work/"timeline.json").write_text(json.dumps(timeline, indent=2)+"\n")
    with wave.open(str(animatic/"narration.wav"), "rb") as original, \
         wave.open(str(work/"narration.wav"), "wb") as revised:
        revised.setparams(original.getparams())
        for row in timeline:
            trim = row["trim_frames"]*SAMPLES_PER_FRAME
            if any(original.readframes(trim)):
                raise ValueError(f'{row["shot"]}: pre-roll contains nonzero PCM samples')
            revised.writeframes(original.readframes(row["original_frames"]*SAMPLES_PER_FRAME-trim))
            tail = row["frames"]-row["original_frames"]+row["trim_frames"]
            revised.writeframes(bytes(tail*SAMPLES_PER_FRAME*original.getsampwidth()))

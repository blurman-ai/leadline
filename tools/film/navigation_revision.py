"""Carry the reviewed takes into the OpenCPN cut and regenerate only changed shots."""
import argparse
import json
import math
import re
import struct
import wave
from pathlib import Path

from animatic import FPS, RATE, SAMPLES_PER_FRAME, normalized_voice
from navigation_cues import CUES, LEAD_TRIM, recognizer_words

REDRAW = {"f0", "k1", "f2a", "f2b", "el", "p1", "f3a", "f3b", "cut", "met",
          "f1", "f4", "f5b", "f5", "f6", "open"}
REMOVED = {
    "f0": {"berth", "question"}, "k1": {"between"}, "f2b": {"question"},
    "el": {"fold", "points", "laws"}, "p1": {"place"},
    "f4": {"caution"}, "f5": {"chart"}, "f6": {"way"},
}


def previous_takes(text):
    takes = {}
    for line in text.splitlines():
        cells = [part.strip() for part in line.split("|")[1:-1]]
        if len(cells) != 7:
            continue
        header = re.fullmatch(r"\d+ `(\w+)`", cells[0])
        if header:
            name = header[1]
            takes[name] = (round(float(cells[1])*FPS), {})
        if not header and (cells[0] or not cells[3]):
            continue
        if not cells[4].replace(".", "", 1).isdigit():
            continue
        key = next(key for key, phrase, *_ in CUES[name] if phrase == cells[3])
        takes[name][1][key] = [cells[3], *map(float, cells[4:])]
    if list(takes) != list(CUES):
        raise ValueError("The cue sheet and reviewed cut have different shots")
    return takes


def spoken(readback, shot, phrase):
    words = recognizer_words(json.loads((readback/f"{shot}-asr.json").read_text()))
    names = [word for word,_ in words]
    target = phrase.split()
    return next(t for i,(_,t) in enumerate(words) if names[i:i+len(target)] == target)


def event(phrase, word, start, duration=0):
    first = round(start*FPS)/FPS
    return [phrase, round(word,3), round(first,3), round(first+round(duration*FPS)/FPS,3)]


def revised_cues(name, cues, words, voice_start):
    changes = ((key, value) for key,value in cues.items() if key not in REMOVED.get(name, ()))
    result = dict(changes)
    if name == "p1":
        word = voice_start+spoken(words,name,"past the edge")
        result["shelf"] = event("past the edge",word,word,1.4)
    if name == "f3a":
        word = voice_start+spoken(words,name,"flat triangles")
        result["joins"] = event("flat triangles",word,word,1.45)
    if name == "cut":
        bed = voice_start+spoken(words,name,"bottom is seven")
        measure = voice_start+spoken(words,name,"seven feet deeper")
        result["bed"] = event("bottom is seven",bed,bed-.16,.8)
        end = result["bed"][3]
        result["ruler"] = event("seven feet deeper",measure,end,.8)
        deeper = voice_start+spoken(words,name,"deeper")
        result["measurement"] = event("deeper",deeper,result["ruler"][3])
    return result


def viewer_take(start, words, wav):
    with wave.open(str(wav),"rb") as voice:
        samples = voice.getnframes()
    lead = 9
    voice_start = (start+lead)/FPS
    speech = normalized_voice(wav,samples)
    threshold = round(32768*10**(-42/20))
    last = max(i for i,(level,) in enumerate(struct.iter_unpack("<h",speech)) if abs(level)>=threshold)
    after = math.ceil((voice_start+(last+1)/RATE)*FPS)/FPS
    result = {}
    for kind,phrase in (("on","opens on top"),("off","switch it off")):
        word = voice_start+spoken(words,"open",phrase)
        result[kind] = event(phrase,word,word)
    result["restore"] = event("after the sentence",after,after)
    count = max(round(result["restore"][2]*FPS)-start+22,
                lead+math.ceil(samples/SAMPLES_PER_FRAME))
    row = dict(shot="open",start_frame=start,frames=count,retained=False,
               voice_start_sample=(start+lead)*SAMPLES_PER_FRAME,voice_samples=samples)
    pcm = bytes(lead*SAMPLES_PER_FRAME*2)+speech
    return row,result,pcm.ljust(count*SAMPLES_PER_FRAME*2,b"\0")


def build(working, animatic, baseline, words):
    old = previous_takes(baseline.read_text())
    source = json.loads((animatic/"timeline.json").read_text())
    timeline, cues = [], {}
    prior_start = start = 0
    with wave.open(str(animatic/"narration.wav"),"rb") as before, \
         wave.open(str(working/"narration.wav"),"wb") as after:
        after.setparams(before.getparams())
        for row in source:
            name = row["shot"]
            if name == "get":
                opened, cues["open"], pcm = viewer_take(start,words,words/"open.wav")
                timeline.append(opened)
                after.writeframes(pcm)
                start += opened["frames"]
            frames, prior_cues = old[name]
            original_frames = row["frames"]
            skipped = LEAD_TRIM.get(name, 0)
            silent = before.readframes(skipped*SAMPLES_PER_FRAME)
            if any(silent):
                raise ValueError(f"{name}: prior trim contains narration")
            pcm = before.readframes((original_frames-skipped)*SAMPLES_PER_FRAME)
            sample = row["voice_start_sample"]+(start-row["start_frame"]-skipped)*SAMPLES_PER_FRAME
            shift = (start-prior_start)/FPS
            shifted = {k:[v[0],*(round(t+shift,3) for t in v[1:])] for k,v in prior_cues.items()}
            cues[name] = revised_cues(name,shifted,words,sample/RATE)
            end = max((round(v[3]*FPS)+21 for v in cues[name].values()),default=start)
            count = max(frames,end-start)
            if name not in REDRAW and count != frames:
                raise ValueError(f"{name}: duration changed for a retained take")
            timeline.append(dict(shot=name,start_frame=start,frames=count,voice_start_sample=sample,
                                 voice_samples=row["voice_samples"],retained_start=prior_start,
                                 retained_frames=frames,retained=name not in REDRAW))
            after.writeframes(pcm.ljust(count*SAMPLES_PER_FRAME*2,b"\0"))
            start += count
            prior_start += frames
    (working/"timeline.json").write_text(json.dumps(timeline,indent=2)+"\n")
    (working/"cues.json").write_text(json.dumps(cues,indent=2)+"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("working","animatic","baseline","words"):
        parser.add_argument(arg,type=Path)
    build(**vars(parser.parse_args()))

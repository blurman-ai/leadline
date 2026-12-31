"""Check the revised drawings at their endpoints before H.264 compression."""
import argparse
import subprocess
from io import BytesIO
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

from card import bend_ring, storyboard_sheet
from motion_navigation import FPS, SIZE, WIDTH
from navigation_takes import LayeredFilm
from style import C, FT

MARKS = {
    "f0": "Berth, Sea, two closure signs and departure track",
    "k1": "Outgoing title, incoming title, charted labels and bend ring",
    "lead": "Leadline title, chart and layer captions, bend ring",
    "f2a": "Strait title, depth labels and cruise track",
    "f2b": "Same cruise track, sounding labels and rebuilt-view title",
    "el": "Flat triangles, Elastic sheet and literature labels",
    "p1": "Charted depths and the two section labels",
    "l6": "Charted depths and the two pit-comparison labels",
    "p2": "Charted depths, straight joins and rebuilt profile labels",
    "head": "Headland and bay rulers, inset curves and labels",
    "p8": "Rule-off and rule-on panel labels and loop",
    "bay": "Deep axis, Bank and Pit labels",
    "wat": "Charted depths and 120 ft waterline ruler",
    "f3a": "Bank-to-bank joins, charted depths and title",
    "f3b": "Channel title and charted depths as the joins are replaced",
    "cut": "Section trace, 12 ft marks, ruler, 7 ft label and title",
    "met": "Methods title and the fifteen tile labels",
    "f1": "Tide, 18 ft and 30 ft callouts, and the fixed bend ring",
    "f4": "The same bend ring, depth labels and confidence key",
    "f5b": "Shallow crosses and the sounding-to-sounding arrows",
    "f5": "Tide, two comparison labels and the clearance ruler",
    "f6": "Tide, Berth, Sea, comparison labels and both AIS tracks",
    "open": "Viewer title and subtitle through both chart states",
    "get": "Summary title and four output captions",
    "cr": "Source headings and citations",
}


def pixel_difference(a, b):
    return ImageChops.difference(a,b).getbbox()


def named_endpoints(film):
    timeline = {row["shot"]: (index,row) for index,row in enumerate(film.timeline)}

    def start(name):
        return timeline[name][1]["start_frame"]

    def end(name,key):
        return round(film.cues[name][key][3]*FPS)

    def check(name, mark, tick, layer):
        index,row = timeline[name]
        bounds = layer.getbbox()
        mask = layer.crop(bounds).getchannel("A").point(lambda value: 255 if value == 255 else 0)
        target = layer.crop(bounds).convert("RGB")
        for i in (tick-start(name),row["frames"]-1):
            frame = film.frame(row,i,index).crop(bounds)
            if pixel_difference(Image.composite(frame,target,mask),target):
                raise ValueError(f"{name}: {mark} changed or is missing")
        return f"| `{name}` | {mark} | {tick/FPS:.3f} | 0 |"

    for key,(mark,radius) in zip(("first","second"),film.port.marks(),strict=True):
        layer = Image.new("RGBA",SIZE)
        film.port.shut(ImageDraw.Draw(layer),*mark,radius)
        yield check("f0",f"{key.title()} closure sign",end("f0",key),layer)

    for name,tick in (("k1",end("k1","soundings")),("f1",start("f1")),("f4",start("f4"))):
        if timeline[name][1]["retained"]:
            continue
        layer = Image.new("RGBA",SIZE)
        bend_ring(ImageDraw.Draw(layer),*film.approved_data(name)["mark"]["bend"][:2])
        yield check(name,"Bend ring",tick,layer)

    wipe = next(tick for tick in range(start("f6"),end("f6","open")+1)
                if film.events("f6",tick/FPS)["open"]*WIDTH >= 1130)
    tide = f"Tide +{film.port.J['level_m']/FT:.1f} ft"
    labels = ((tide,1560,47,"curve","ink",30,start("f6")),
              ("By the chart",1130,500,"gap","text",36,
               round(film.cues["f6"]["chart"][2]*FPS)+1),
              ("Rebuilt seabed",1130,980,"go","text",36,wipe))
    for label,x,y,fill,ink,size,tick in labels:
        layer = Image.new("RGBA",SIZE)
        film.port.pill(ImageDraw.Draw(layer),x,y,label,C[fill],C[ink],size)
        yield check("f6",label,tick,layer)


def audit(film, tables, stills, reviewed_video=None):
    lines = [
        "# Navigation drawing endpoints", "",
        "All times are on the final timeline. The endpoint is the first frame at full",
        "coverage. The last two seconds of the departure and the final rest use the same",
        "track raster as the drawing. The white ship symbol is a separate overlay.", "",
        "| Shot | Tracks, labels, rings and marks | Last endpoint (s) | Rest comparison |",
        "|---|---|---:|---|",
    ]
    stills.mkdir(parents=True,exist_ok=True)
    for index,row in enumerate(film.timeline):
        name, start, count = row["shot"],row["start_frame"],row["frames"]
        endpoint = max((round(v[3]*FPS) for v in film.cues[name].values()),default=start)
        if row["retained"]:
            outcome, picture = "Reviewed video copied as H.264 packets", film.still[name]
            if reviewed_video is not None:
                time = (row["retained_start"]+row["retained_frames"]-2)/FPS
                frame = subprocess.check_output(["ffmpeg","-v","error","-threads","1",
                    "-ss",f"{time:.8f}","-i",str(reviewed_video),"-frames:v","1",
                    "-an","-c:v","png","-threads","1","-f","image2pipe","-"])
                with Image.open(BytesIO(frame)) as decoded:
                    picture = decoded.convert("RGB")
        else:
            rest = film.frame(row,count-1,index)
            picture = film.frame(row,endpoint-start,index)
            if pixel_difference(rest,picture):
                raise ValueError(f"{name}: completion frame differs from the rest frame")
            outcome = "0 pixels changed before encoding"
        picture.save(stills/f"{name}.png")
        lines.append(f'| `{name}` | {MARKS[name]} | {endpoint/FPS:.3f} | {outcome} |')
    lines += ["", "The following marks also match their drawn raster at the first fully",
              "visible frame and at the shot's rest, even when the map behind them changes.",
              "", "| Shot | Mark | Fully visible (s) | Changed pixels |", "|---|---|---:|---:|"]
    lines.extend(named_endpoints(film))
    lines += ["","| Track layer | Complete on screen (s) | Partial masks | Established pixels differing from the complete track |",
              "|---|---:|---|---:|"]
    def arrival(name):
        return f'{round(film.cues[name]["ship"][3]*FPS)/FPS:.3f}'

    track_times = {"f0": arrival("f0"), "f2a / f2b": f'{arrival("f2a")}, carried across the bridge',
                   "f6": f'Upper at the cut, lower at {arrival("f6")}'}
    for name,track in (("f0",film.departure_track("PLAN")),("f2a / f2b",film.alaska_track),
                       ("f6",film.departure_track("PAIR"))):
        complete = Image.new("RGB",SIZE)
        track.draw(complete,1)
        for fraction in (.25,.5,.75,.98):
            partial = Image.new("RGB",SIZE)
            track.draw(partial,fraction,marker=False)
            revealed = partial.convert("L").point(lambda v: 255 if v else 0)
            comparison = Image.composite(complete,partial,revealed)
            if pixel_difference(partial,comparison):
                raise ValueError(f"{name}: track changed colour or width after drawing")
        lines.append(f"| {name} | {track_times[name]} | 25%, 50%, 75%, 98% | 0 |")
    strait = [(i,row) for i,row in enumerate(film.timeline) if row["shot"] in {"f2a","f2b"}]
    if not any(row["retained"] for _,row in strait):
        (i,chart),(j,rebuilt) = strait
        if pixel_difference(film.frame(chart,chart["frames"]-1,i),film.frame(rebuilt,0,j)):
            raise ValueError("The chart, its values or the track changed at the strait cut")
        lines += ["", "The last `f2a` frame and the first `f2b` frame match at every pixel",
                  "before encoding, including the 18 ft and 300 ft labels."]
    tables.write_text("\n".join(lines)+"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("animatic","working","table","storyboard"):
        parser.add_argument(arg,type=Path)
    parser.add_argument("--reviewed-video",type=Path)
    args = parser.parse_args()
    film = LayeredFilm(args.animatic.resolve(),args.working.resolve(),"final")
    stills = args.working/"reviewed-rest"
    audit(film,args.table,stills,args.reviewed_video)
    storyboard_sheet(stills,args.storyboard)

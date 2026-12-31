"""Encode the layered navigation edit by shot and preserve the approved water and methods takes."""
import argparse
import json
import os
import subprocess
from pathlib import Path

from motion_navigation import FPS, HEIGHT, WIDTH, encode_shot
from navigation_takes import LayeredFilm

PRESERVED = {"wat", "met", "cr"}


def preserved(phase, source, row, target):
    if target.exists():
        return target
    temp = target.with_suffix(".part.mp4")
    start = f'{row.get("retained_start", row.get("original_start"))/FPS:.9f}'
    end = row.get("retained_frames", row.get("original_frames"))
    if phase == "final":
        options = ["-c:v", "copy"]
    else:
        options = ["-filter_threads", "1", "-vf", f"scale={WIDTH//2}:{HEIGHT//2}",
                   "-c:v", "libx264", "-threads", "4", "-preset", "veryfast", "-crf", "19"]
    subprocess.run(["ffmpeg","-nostdin","-v","error","-y","-threads","1","-ss",start,"-i",str(source),
                    "-frames:v",str(end),"-an",*options,"-video_track_timescale","30000",
                    "-movie_timescale","30000",str(temp)],check=True)
    result = json.loads(subprocess.check_output(["ffprobe","-v","error","-select_streams","v",
                                                 "-show_entries","stream=nb_frames","-of","json",str(temp)]))
    if int(result["streams"][0]["nb_frames"]) != end:
        raise ValueError(f"Wrong number of frames in the preserved {row['shot']} take")
    temp.replace(target)
    print(row["shot"],"preserved",flush=True)
    return target


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("animatic",type=Path)
    p.add_argument("work",type=Path)
    p.add_argument("previous",type=Path)
    p.add_argument("phase",choices=("draft","final"))
    p.add_argument("--only",nargs="+")
    p.add_argument("--copy-audio",action="store_true",help="Keep the reviewed audio packets from the source cut")
    args=p.parse_args()
    work=args.work.resolve()
    film=LayeredFilm(args.animatic.resolve(),work,args.phase)
    folder=work/args.phase/"edit"
    folder.mkdir(parents=True,exist_ok=True)
    shot_files=[]
    for i,row in enumerate(film.timeline):
        name=row["shot"]
        if args.only and name not in args.only:
            continue
        retained = row["retained"] if "retained" in row else name in PRESERVED
        if retained:
            path=preserved(args.phase,args.previous,row,folder/f"{i+1:02}-{name}.mp4")
        else:
            path=encode_shot(film,row,i,folder)
        shot_files.append((path,row["frames"]))
    if args.only:
        return
    sequence=folder/"sequence.txt"
    sequence.write_text("".join(f"file '{path.name}'\nduration {frames/FPS:.9f}\n"
                                for path,frames in shot_files))
    target=work/f"{args.phase}.mp4"
    pending=target.with_suffix(".part.mp4")
    audio = [str(args.previous),"-c:a","copy"] if args.copy_audio else [
        str(work/"narration.wav"),"-c:a","aac","-b:a","128k"]
    subprocess.run(["ffmpeg","-nostdin","-v","error","-y","-threads","1","-f","concat","-safe","0",
                    "-i",str(sequence),"-i",audio[0],"-map","0:v","-map","1:a",
                    "-c:v","copy",*audio[1:],"-movie_timescale","30000",
                    "-movflags","+faststart",str(pending)],check=True)
    pending.replace(target)
    print(target,target.stat().st_size,flush=True)


if __name__=="__main__":
    os.environ.setdefault("OPENBLAS_NUM_THREADS","1")
    main()

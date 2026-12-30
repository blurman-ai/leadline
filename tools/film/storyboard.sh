#!/bin/bash
# The ten stills of the navigation film; run in the working directory (data/film259_style). About 4 minutes on the GPU.
B=dl/blender-5.0.1-linux-x64/blender; mkdir -p sb
r(){ o=$1; shift; timeout 90 $B -b -P shot.py -- "$1" "$2" "$3" "$PWD/sb/$o.png" 100 96 "${@:4}" 2>&1 | grep -E 'refused|Error:' | sed "s/^/$o /"; }
M=mark=bend:2100:5305; CI=iso=1,2,3,4,5,6,7,8,9,10,11,12,13,14; A=iso=10,20,30,40,50,60,80,100,150,200,300; I=iso=.6,1.2,1.8,2.4,3,3.6,4.2,4.8,5.4
r f0 cooper band PLAN track $M
r f1 cooper nogo OBLIQUE need=6.4008 $CI gold=5.4864 $M
r f2a favorite band OBLIQUE track
r f2b favorite bed OBLIQUE track $A
r f3a lmoeenaive bed OBLIQUE $I
r f3b lmoee bed OBLIQUE $I
r f3c lituya bed OBLIQUE iso=5,10,15,20,25,30,35,40,45,50,60,70,80,90,100,110,120
r f4 cooper confidence OBLIQUE $M
r f6 cooper nogo PLAN need=6.4008 $CI track $M
uv run -q --no-project --with numpy --with pillow python section.py
uv run -q --no-project --with pillow python card.py

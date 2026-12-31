#!/bin/bash
# The stills of the navigation film; run in the working directory (data/film259_style). Parts: storyboard.sh a|b|c|flat|port|card, none = all. EL = folder of the four-point sheet (#259).
B=dl/blender-5.0.1-linux-x64/blender; mkdir -p sb; EL=${EL:-$HOME/projects/leadline/data/demo259/elastic_four_points}; PY="uv run -q --no-project --with numpy --with scipy --with pillow python"; M=mark=bend:2100:5305
r(){ o=$1; shift; timeout 200 $B -b -P shot.py -- "$1" "$2" "$3" "$PWD/sb/$o.png" 100 96 "${@:4}" 2>&1 | grep -E 'refused|shallowest|Error:|SOUNDINGS|line [0-9]' | sed "s/^/$o /"; }
s(){ o=$1; shift; $PY section.py rule sb/$o.png "$@"; }
a(){ r f0 cooper band PLAN track $M & r k1 cooper chart PLAN $M & r f1 cooper nogo OBLIQUE need=6.4008 lines $M & wait; r f2a favorite band OBLIQUE track & r f2b favorite bed OBLIQUE track lines & wait; }
b(){ r head lituya bed HEAD lines & r p8 lituya bed CLOSE lines without=lituyap8 & r f3a lmoeenaive bed OBLIQUE lines & wait; r f3b lmoee bed OBLIQUE lines & r bay lituya bed BAY lines axis=lituya mark=bank:6726:5442,pit:6703:6078 & wait; }
c(){ r wat lituya bed BAY lines water=36.5 & r f4 cooper confidence OBLIQUE $M & r f6 cooper nogo PLAN need=6.4008 lines track $M & wait; el; }
# REPO, LIB: the sources and libleadline_product.a of the build that made the other surfaces
el(){ g++ -std=c++20 -O2 -I$REPO/src $REPO/tools/film/elastic_export.cpp $LIB -o elastic_export -lpthread && ./elastic_export $EL/saddle_inverse.chart 24 sheet4 && $PY elastic_mesh.py $EL/saddle_inverse.chart sheet4 sheet.npz &&
 timeout 200 $B -b -P elastic.py -- sheet.npz $PWD/sb/el.png 100 96 2>&1 | grep -E 'Error:|line [0-9]'; }
flat(){ L="lituya.chart"; Z=lituya.surface.glb
 s p1 $L lituya.p1.surface.glb $Z 2744,5971 2540,5440 2499,5333 dx=130 dy=-190 & s l6 $L lituya.l6.surface.glb $Z 7188,5150 7191,5271 7184,5605 7230,6397 7293,6713 7256,6938 7262,7035 with=.42 &
 s p2 $L lituyanaive.surface.glb $Z 4228,4803 4580,4991 4437,5445 4483,5952 4500,6150 off=Straight_between_charted_depths on=Rebuilt with=.35 &
 s cut lmoee.chart lmoeenaive.surface.glb lmoee.surface.glb 3600,4500 3600,5350 off=Flat_triangles on=Channel_bed & $PY section.py tide sb/f5.png &
 $PY section.py pair sb/pair.png $L $Z Headland:7256,6938:7293,6713:7230,6397:7180,6100 Bay:5927,7104:5670,6940:5428,6846:4966,6788:4800,6770 & wait; }
port(){ r chart cooperport gochart PLAN track & r pairchart cooperport gochart PAIR track & r pairbed cooperport go PAIR lines track & r hops cooperport chart BEND thin=.55 & wait; $PY port.py f0 f5 f5b f6; }  # the way out of the port; first README, step 9
card(){ $PY card.py; }
for q in ${@:-flat a b c card}; do $q; done

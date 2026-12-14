#!/bin/bash
set -euo pipefail
s=scratch/inverse
p=data-local/inverse
d=backlog/glm/inverse_study
g++ -std=c++17 -Wall -Wextra -O2 "$s/bend.cpp" -o "$p/bend-v2"
g++ -std=c++17 -Wall -Wextra -O2 "$s/match.cpp" -o "$p/match"
"$p/match" --selftest >"$d/match-tests.txt"
"$p/match" "$d"/fixtures/*.plot >"$d/after-direction.txt"
"$p/match" --top=1 "$p"/{base,verify32,link4}.plot >"$d/match.txt"
awk '/^===/{file=$2}/^tol /{t=$2}/^  match /{gsub(/[(),]/,"");print file,t,$11,$12,$14,$15,$17,$18,$20,$21}' "$d"/{after-direction,match}.txt >"$d/anchors.txt"
"$p/bend-v2" --audit <"$d/anchors.txt" >"$d/angles.txt"
awk '$2==5 && /needle.plot/ && $4==1 && $5>120 {needle++}
$2==5 && /antiparallel.plot/ && $4==1 && $5<1 {reverse++}
$2==5 && /plain.plot|split.plot/ && $4==1 && $5<1 {straight++}
END{print "spike",needle,"opposite",reverse,"straight",straight;exit !(needle==1&&reverse==1&&straight==2)}' "$d/angles.txt"
(cd "$p" && ./bend-v2 --fixed *.plot) |cmp - "$d/fixed.txt"
(cd "$p" && ./bend-v2 $(awk 'NR>1&&!a[$1]++{print $1}' "../../$d/bend.txt")) |cmp - "$d/bend.txt"

#!/bin/bash
set -euo pipefail
p=data-local/inverse
d=backlog/glm/inverse_study
awk '$1!~/^(normal0|tipfine|width32|repeat|audit32|tiplocal32|tiplocal64|tip4096|tip16384|repeat4).plot$/' "$d/fixed.txt" >"$d/catalog.txt"
g++ -std=c++17 -Wall -Wextra -O2 scratch/inverse/families.cpp -o "$p/families"
"$p/families" <"$d/catalog.txt" >"$d/families.txt"
awk '$2=="long"{print "data-local/inverse/" $1}' "$d/catalog.txt" |xargs "$p/match" --top=1 >"$d/runs.txt"
awk '/^===/{file=$2}/^tol /{t=$2}/^  match /{gsub(/[(),]/,"");print file,t,$11,$12,$14,$15,$17,$18,$20,$21}' "$d/runs.txt" >"$d/candidates.txt"
"$p/bend-v2" --audit <"$d/candidates.txt" >"$d/quality.txt"
awk '/^===/{p=$2}/^tol /{t=$2;print p,t,$(NF-1)}' "$d/runs.txt" >"$d/lengths.txt"
awk 'NR==FNR{len[$1,$2+0]=$3;next}FNR>1{n++;k=$1 SUBSEP ($2+0);if(!(k in len))exit 1;print $1,$2,len[k],$3,$4,$5,$6,$7,$8,$9,$10}END{if(n!=294)exit 1}' "$d"/{lengths,quality}.txt >"$d/ranked.txt"

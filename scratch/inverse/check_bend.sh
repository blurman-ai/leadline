#!/bin/bash
set -eu
cd data-local/inverse
mkdir -p check
cat >check/right.plot <<'EOF'
PLAN REF 29500 37400 30700 37400
PLAN RECON 30100 37900 30100 37400
PLAN RECON 29500 37400 30100 37400
EOF
cat >check/parallel.plot <<'EOF'
PLAN REF 29500 37400 30700 37400
PLAN RECON 30700 37403 29500 37403
EOF
./bend check/right.plot check/parallel.plot | awk '
$1=="check/right.plot" && $4==0 && $5==90 {right++}
$1=="check/parallel.plot" && $4==0 && $5==0 && $6==3 && $7==3 {parallel++}
END{print "right angle",right,"parallel",parallel;exit !(right==4 && parallel==4)}'
cp check/right.plot check/branch.plot
echo 'PLAN RECON 30100 37400 30200 37700' >>check/branch.plot
if ./bend check/branch.plot >check/branch.out 2>&1; then exit 1; fi
grep 'branch in crop' check/branch.out

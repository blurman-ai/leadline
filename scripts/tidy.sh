#!/usr/bin/env bash
# clang-tidy over src/, every file, with the report of an unchanged file taken from a cache.
# A report is reused only when nothing that can change it has changed: the tool version, .clang-tidy,
# the compile command, and the bytes of the file and of every header it includes, system headers too.
# Usage: scripts/tidy.sh <build dir with compile_commands.json>
# Prints the warnings. Exit 1 when the tool itself failed on a file; warnings alone do not fail.
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD="$(cd "$1" && pwd)"
CACHE="${LEADLINE_TIDY_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/leadline-tidy}"
mkdir -p "$CACHE"
# The cache is shared by all worktrees, so paths inside the keys and reports are relative to the tree.
TOOL="$(clang-tidy --version | sha256sum) $(sha256sum < .clang-tidy) $(sha256sum < scripts/tidy.sh)"
export ROOT BUILD CACHE TOOL

one() {
  local src="$1" flags deps key out rc
  flags="$(python3 - "$BUILD/compile_commands.json" "$ROOT/$src" <<'PY'
import json, shlex, sys
for entry in json.load(open(sys.argv[1])):
    if entry["file"] == sys.argv[2]:
        args = shlex.split(entry["command"])[1:]
        print("\n".join(a for a in args if a[:2] in ("-I", "-D", "-O") or a.startswith(("-std", "-W", "-f"))))
        break
PY
)"
  # A file outside the build still gets checked: clang-tidy borrows the flags of its neighbour.
  [ -n "$flags" ] || flags="$(printf '%s\n' -std=c++20 "-I$ROOT/src")"
  mapfile -t args <<< "$flags"
  if deps="$(g++ "${args[@]}" -M "$src" 2>/dev/null)"; then
    key="$( { echo "$TOOL $src ${flags//$ROOT/.}"
              tr -d '\\\n' <<< "${deps#*:}" | xargs -n 200 sha256sum | sed "s|$ROOT/||"; } | sha256sum | cut -d' ' -f1)"
  else
    key=""
  fi
  if [ -n "$key" ] && [ -f "$CACHE/$key" ]; then
    echo "$src" >&3
    cat "$CACHE/$key"
    return 0
  fi
  out="$(clang-tidy -p "$BUILD" "$src" 2>&1)"
  rc=$?
  out="$(grep -E "warning:|error:" <<< "$out" | sed "s|$ROOT/||g")"
  printf '%s' "${out:+$out$'\n'}"
  if [ "$rc" -ne 0 ]; then
    echo "clang-tidy: FAIL on $src (rc=$rc)"
    return 1
  fi
  if [ -n "$key" ]; then
    printf '%s' "${out:+$out$'\n'}" > "$CACHE/$key.$$" && mv "$CACHE/$key.$$" "$CACHE/$key"
  fi
}
export -f one

HITS="$(mktemp)"
trap 'rm -f "$HITS"' EXIT
# Half the cores: each process holds a whole translation unit in memory.
# Largest files first, so that one long file does not run alone at the end.
find src -name '*.cpp' -printf '%s %p\n' | sort -rn | cut -d' ' -f2 \
  | xargs -P "$(( ($(nproc) + 1) / 2 ))" -I{} bash -c 'one "$1"' _ {} 3>>"$HITS"
RC=$?
echo "clang-tidy: $(find src -name '*.cpp' | wc -l) files, $(wc -l < "$HITS") unchanged since their last report"
[ "$RC" -eq 0 ]

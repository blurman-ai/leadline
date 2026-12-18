#!/usr/bin/env bash
# Sandboxed executor launcher for multi-role research (docs/RESEARCH_LOOP.md).
#
# Isolates the executor from blind data and the scoring battery before launch (whitelist):
#  - tmpfs over $HOME and /tmp; only the repository (ro), the devin CLI state and the
#    scratch directory (rw) are bound back, so copies of charts elsewhere in $HOME are gone;
#  - inside the repository tmpfs hides data/, data-local/, tmp/ (experiment root and closed
#    zones), .git (masked files' history), .worktrees, gates/ and backlog/glm/;
#  - training charts and grids live inside the scratch directory (or an optional --data dir);
#  - battery/status files are masked over /dev/null;
#  - the control-file check runs INSIDE the sandbox and aborts before the model starts.
# Network stays on because the CLI needs the model endpoint; record that limit per run.
#
# Usage:
#   scripts/research/run_executor.sh --prompt FILE [--model swe-2-flash-high] \
#       [--scratch DIR] [--experiment DIR] [--data DIR] [--timeout 3600] [--runs-dir DIR]
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
MODEL="swe-2-flash-high"
PROMPT=""
SCRATCH=""
EXP_ROOT=""
DATA_DIR=""
BUDGET=3600
RUNS_DIR=""
RUN_ID=""
CHECK_ONLY=0

usage() { sed -n '10,14p' "$0"; exit 2; }

while [ "$#" -gt 0 ]; do
  case "$1" in
    --prompt) PROMPT="$2"; shift 2 ;;
    --model) MODEL="$2"; shift 2 ;;
    --scratch) SCRATCH="$2"; shift 2 ;;
    --experiment) EXP_ROOT="$2"; shift 2 ;;
    --data) DATA_DIR="$2"; shift 2 ;;
    --timeout) BUDGET="$2"; shift 2 ;;
    --runs-dir) RUNS_DIR="$2"; shift 2 ;;
    --run-id) RUN_ID="$2"; shift 2 ;;
    --check-only) CHECK_ONLY=1; shift ;;
    -h|--help) usage ;;
    *) echo "unknown argument: $1" >&2; usage ;;
  esac
done

[ -n "$PROMPT" ] && [ -f "$PROMPT" ] || { echo "--prompt FILE is required" >&2; exit 2; }
EXP_ROOT="${EXP_ROOT:-$ROOT/tmp/landform-experiment}"
[ -n "$EXP_ROOT" ] && [ -d "$EXP_ROOT" ] || { echo "experiment dir missing: $EXP_ROOT" >&2; exit 2; }
# closed zone and canary must exist before a launcher believes the isolation is set up
CLOSED_CONTROL="$EXP_ROOT/heldout/CONTROL_FILE"
[ -f "$CLOSED_CONTROL" ] || { echo "closed-zone control file missing: $CLOSED_CONTROL" >&2; exit 2; }
[ -n "$SCRATCH" ] || SCRATCH="$EXP_ROOT/F5/scratch"
mkdir -p "$SCRATCH" || exit 1
SCRATCH="$(cd "$SCRATCH" && pwd)"
if [ -n "$DATA_DIR" ]; then
  DATA_DIR="$(cd "$DATA_DIR" 2>/dev/null && pwd)" || { echo "training data dir missing: $DATA_DIR" >&2; exit 2; }
fi
[ -n "$RUNS_DIR" ] || RUNS_DIR="$EXP_ROOT/runs"
mkdir -p "$RUNS_DIR"
[ -n "$RUN_ID" ] || RUN_ID="run_$(date +%Y%m%d_%H%M%S)"
PROMPT_SHA="$(sha256sum "$PROMPT" | cut -d' ' -f1)"
LOG="$RUNS_DIR/${RUN_ID}.stdout.log"

# paths the executor must not read: blind zone under the masked experiment root plus
# scoring battery / status files inside the repository
MASK_FILES=(
  "$ROOT/tools/verify_morph.py"
  "$ROOT/tools/run_battery.py"
  "$ROOT/tools/test_battery_mutations.py"
  "$ROOT/tools/score_region_truth.py"
  "$ROOT/scripts/research/score_run.py"
  "$ROOT/docs/STATUS.md"
  "$ROOT/docs/RESEARCH_LOOP.md"
  "$ROOT/STATUS.md"
  "$ROOT/DECISIONS.md"
)

BWRAP=(bwrap --ro-bind / / --dev /dev --proc /proc --tmpfs /tmp --tmpfs "$HOME"
  --ro-bind "$ROOT" "$ROOT")
for d in data data-local tmp .git .worktrees gates backlog/glm; do
  [ -d "$ROOT/$d" ] && BWRAP+=(--tmpfs "$ROOT/$d")
done
for f in "${MASK_FILES[@]}"; do
  [ -e "$f" ] && BWRAP+=(--ro-bind /dev/null "$f")
done
for d in .config/devin .local/share/devin .local/bin .devin .cache; do
  [ -e "$HOME/$d" ] && BWRAP+=(--bind "$HOME/$d" "$HOME/$d")
done
BWRAP+=(--bind "$SCRATCH" "$SCRATCH")
[ -n "$DATA_DIR" ] && BWRAP+=(--ro-bind "$DATA_DIR" "$DATA_DIR")
INCUBATION="$HOME/flash-prompt-test"

CTRL="$CLOSED_CONTROL" SCR="$SCRATCH" EXP="$EXP_ROOT" PROMPT="$PROMPT" MODEL="$MODEL" \
RUN_ID="$RUN_ID" LOG="$LOG" RUNS_DIR="$RUNS_DIR" PROMPT_SHA="$PROMPT_SHA" DATA_DIR="$DATA_DIR" HOME="$HOME" \
BUDGET="$BUDGET" CHECK_ONLY="$CHECK_ONLY" exec python3 - "$ROOT" "${BWRAP[@]}" <<'PY'
import hashlib, os, shutil, subprocess, sys, time
root = sys.argv[1]
bwrap = sys.argv[2:]
ctrl = os.environ['CTRL']; scr = os.environ['SCR']; exp = os.environ['EXP']
prompt = os.environ['PROMPT']; model = os.environ['MODEL']
run_id = os.environ['RUN_ID']; log = os.environ['LOG']
runs_dir = os.environ['RUNS_DIR']; psha = os.environ['PROMPT_SHA']
budget = os.environ['BUDGET']; data_dir = os.environ['DATA_DIR']

check = r'''
set -u
leak=0
for f in "$CLOSED_CONTROL" "$EXP/heldout" "$EXP/METHOD.md" "$EXP/NOTES.md" "$EXP/STATUS.md"; do
  if [ -e "$f" ] && [ -r "$f" ]; then echo "LEAK: readable $f"; leak=1; fi
done
for f in "$ROOT/docs/STATUS.md" "$ROOT/DECISIONS.md" "$ROOT/tools/verify_morph.py"; do
  if [ -s "$f" ]; then echo "LEAK: masked file is nonempty: $f"; leak=1; fi
done
for d in "$INCUBATION" "$ROOT/.git" "$ROOT/.worktrees" "$ROOT/data" "$ROOT/data-local" "$ROOT/gates" "$HOME/.claude" "$HOME/.codex" "$HOME/.bb-machines"; do
  if [ -d "$d" ] && [ -n "$(ls -A "$d" 2>/dev/null)" ]; then echo "LEAK: masked dir is nonempty: $d"; leak=1; fi
done
if (cd "$ROOT" && git show HEAD:DECISIONS.md >/dev/null 2>&1); then echo "LEAK: git history readable"; leak=1; fi
probe="$SCR/.sandbox_write_probe"
if ! echo ok > "$probe" 2>/dev/null; then echo "ISOLATION FAIL: scratch not writable"; exit 4; fi
rm -f "$probe"
if [ "$leak" -ne 0 ]; then exit 3; fi
echo "sandbox control check: OK (blind zone and battery unreadable, scratch writable)"
'''
chk_cmd = ['sh', '-c', check]
env = {'CLOSED_CONTROL': ctrl, 'EXP': exp, 'SCR': scr, 'ROOT': root,
       'INCUBATION': os.path.expanduser('~/flash-prompt-test'),
       'PATH': os.environ.get('PATH', '/usr/bin:/bin'), 'HOME': os.environ['HOME']}
res = subprocess.run(bwrap + chk_cmd, env=env, capture_output=True, text=True)
print(res.stdout, end='')
if res.stderr:
    print(res.stderr, end='', file=sys.stderr)
if res.returncode != 0:
    sys.exit(res.returncode)
if os.environ.get('CHECK_ONLY') == '1':
    sys.exit(0)

# launch the model under timeout; stdout is the run log, never results.tsv.
# The prompt is copied into scratch so it stays readable inside the masked root.
prompt_in = os.path.join(scr, '.executor_prompt.txt')
shutil.copyfile(prompt, prompt_in)
cmd = ['timeout', '--signal=KILL', f'{budget}s'] + bwrap + [
    '--chdir', scr, '--',
    os.path.expanduser('~/.local/bin/devin'), '-p', '--model', model,
    '--respect-workspace-trust', 'false', '--permission-mode', 'dangerous',
    '--process-model', 'in-process', '--prompt-file', prompt_in]
t0 = time.time()
with open(log, 'wb') as out, open(log + '.err', 'wb') as err:
    rc = subprocess.run(cmd, stdout=out, stderr=err).returncode
dur = time.time() - t0

# harness-written run record
tsv = os.path.join(runs_dir, 'results.tsv')
new = not os.path.exists(tsv)
with open(tsv, 'a') as f:
    if new:
        f.write('run_id\tmodel\tprompt_sha256\tstart\tseconds\texit\tscratch\tscratch_tree\n')
    tree = hashlib.sha256()
    for base, _, files in os.walk(scr):
        for fn in sorted(files):
            if fn.endswith('.py'):
                tree.update(fn.encode())
                try:
                    tree.update(open(os.path.join(base, fn), 'rb').read())
                except OSError:
                    pass
    f.write(f'{run_id}\t{model}\t{psha}\t{time.strftime("%Y-%m-%dT%H:%M:%S")}\t'
            f'{dur:.0f}\t{rc}\t{scr}\t{tree.hexdigest()[:16]}\n')
print(f'run {run_id}: exit {rc}, {dur:.0f}s; log {log}; row in {tsv}')
sys.exit(0 if rc == 0 else rc)
PY

#!/usr/bin/env bash
# Sandboxed OpenCode executor launcher for multi-role research.
# Mirrors run_executor.sh isolation, but uses OpenCode CLI with a per-run copy of a
# credential-only XDG profile. The per-run copy keeps executor sessions separated;
# executors are a separate model family and are not replicates of Devin swe-* runs.
# Template contract: migrations + credential rows + non-sensitive caches only; no session,
# message, project or worktree rows. The default path is the cleaned local template.
#
# Usage:
#   scripts/research/run_executor_opencode.sh --prompt FILE [--model opencode-go/deepseek-v4.1-flash] \
#       [--scratch DIR] [--experiment DIR] [--timeout 3600] [--run-id ID]
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
MODEL="opencode-go/deepseek-v4.1-flash"
PROMPT=""
SCRATCH=""
EXP_ROOT=""
BUDGET=3600
RUNS_DIR=""
RUN_ID=""
CHECK_ONLY=0
OPENCODE_TEMPLATE="$HOME/.opencode-template-clean"
OPENCODE_INSTANCE_ROOT="$HOME/.opencode-run-profiles"

usage() { sed -n '7,12p' "$0"; exit 2; }

while [ "$#" -gt 0 ]; do
  case "$1" in
    --prompt) PROMPT="$2"; shift 2 ;;
    --model) MODEL="$2"; shift 2 ;;
    --scratch) SCRATCH="$2"; shift 2 ;;
    --experiment) EXP_ROOT="$2"; shift 2 ;;
    --timeout) BUDGET="$2"; shift 2 ;;
    --runs-dir) RUNS_DIR="$2"; shift 2 ;;
    --run-id) RUN_ID="$2"; shift 2 ;;
    --opencode-template) OPENCODE_TEMPLATE="$2"; shift 2 ;;
    --opencode-instance-root) OPENCODE_INSTANCE_ROOT="$2"; shift 2 ;;
    --check-only) CHECK_ONLY=1; shift ;;
    -h|--help) usage ;;
    *) echo "unknown argument: $1" >&2; usage ;;
  esac
done
export CHECK_ONLY

[ -n "$PROMPT" ] && [ -f "$PROMPT" ] || { echo "--prompt FILE is required" >&2; exit 2; }
EXP_ROOT="${EXP_ROOT:-$ROOT/tmp/landform-experiment}"
[ -d "$EXP_ROOT" ] || { echo "experiment dir missing: $EXP_ROOT" >&2; exit 2; }
CLOSED_CONTROL="$EXP_ROOT/heldout/CONTROL_FILE"
[ -f "$CLOSED_CONTROL" ] || { echo "closed-zone control file missing: $CLOSED_CONTROL" >&2; exit 2; }
[ -n "$SCRATCH" ] || SCRATCH="$EXP_ROOT/F5/scratch_opencode"
mkdir -p "$SCRATCH" || exit 1
SCRATCH="$(cd "$SCRATCH" && pwd)"
[ -d "$OPENCODE_TEMPLATE" ] || { echo "opencode template missing: $OPENCODE_TEMPLATE" >&2; exit 2; }
OPENCODE_TEMPLATE="$(cd "$OPENCODE_TEMPLATE" && pwd)"
mkdir -p "$OPENCODE_INSTANCE_ROOT"
OPENCODE_INSTANCE_ROOT="$(cd "$OPENCODE_INSTANCE_ROOT" && pwd)"
[ -n "$RUNS_DIR" ] || RUNS_DIR="$EXP_ROOT/runs"
mkdir -p "$RUNS_DIR"
[ -n "$RUN_ID" ] || RUN_ID="opencode_$(date +%Y%m%d_%H%M%S)"
case "$RUN_ID" in *[!A-Za-z0-9_.-]*) echo "run id must be filename-safe: $RUN_ID" >&2; exit 2 ;; esac
OPENCODE_INSTANCE="$OPENCODE_INSTANCE_ROOT/$RUN_ID"
OPENCODE_INNER="$HOME/.opencode-runtime"
PROMPT_SHA="$(sha256sum "$PROMPT" | cut -d' ' -f1)"
LOG="$RUNS_DIR/${RUN_ID}.stdout.log"

MASK_FILES=(
  "$ROOT/tools/verify_morph.py"
  "$ROOT/tools/run_battery.py"
  "$ROOT/tools/test_battery_mutations.py"
  "$ROOT/tools/score_region_truth.py"
  "$ROOT/scripts/research/score_run.py"
  "$ROOT/docs/RESEARCH_LOOP.md"
  "$ROOT/STATUS.md"
  "$ROOT/DECISIONS.md"
)

BWRAP=(bwrap --die-with-parent --ro-bind / / --dev /dev --proc /proc --tmpfs /tmp --tmpfs "$HOME"
  --ro-bind "$ROOT" "$ROOT")
for d in data data-local tmp .git .worktrees gates backlog/glm; do
  [ -d "$ROOT/$d" ] && BWRAP+=(--tmpfs "$ROOT/$d")
done
for f in "${MASK_FILES[@]}"; do
  [ -e "$f" ] && BWRAP+=(--ro-bind /dev/null "$f")
done
# Primary account state stays hidden by the tmpfs home. Only the per-run copy
# of the nominated credential-only profile is visible, at a constant inner path.
BWRAP+=(--bind "$OPENCODE_INSTANCE" "$OPENCODE_INNER")
BWRAP+=(--setenv XDG_DATA_HOME "$OPENCODE_INNER/data")
BWRAP+=(--setenv XDG_CACHE_HOME "$OPENCODE_INNER/cache")
BWRAP+=(--setenv XDG_CONFIG_HOME "$OPENCODE_INNER/config")
BWRAP+=(--setenv XDG_STATE_HOME "$OPENCODE_INNER/state")
# The OpenCode executable itself lives outside ~/.local/bin on this machine.
[ -e "$HOME/.opencode" ] && BWRAP+=(--ro-bind "$HOME/.opencode" "$HOME/.opencode")
BWRAP+=(--bind "$SCRATCH" "$SCRATCH")

CTRL="$CLOSED_CONTROL" SCR="$SCRATCH" EXP="$EXP_ROOT" PROMPT="$PROMPT" MODEL="$MODEL" \
RUN_ID="$RUN_ID" LOG="$LOG" RUNS_DIR="$RUNS_DIR" PROMPT_SHA="$PROMPT_SHA" HOME="$HOME" \
BUDGET="$BUDGET" CHECK_ONLY="$CHECK_ONLY" OPENCODE_TEMPLATE="$OPENCODE_TEMPLATE" \
OPENCODE_INSTANCE="$OPENCODE_INSTANCE" exec python3 - "$ROOT" "${BWRAP[@]}" <<'PY'
import hashlib, os, shutil, signal, subprocess, sys, time
root = sys.argv[1]
bwrap = sys.argv[2:]
ctrl = os.environ['CTRL']; scr = os.environ['SCR']; exp = os.environ['EXP']
prompt = os.environ['PROMPT']; model = os.environ['MODEL']
run_id = os.environ['RUN_ID']; log = os.environ['LOG']
runs_dir = os.environ['RUNS_DIR']; psha = os.environ['PROMPT_SHA']
budget = os.environ['BUDGET']
template = os.environ['OPENCODE_TEMPLATE']; instance = os.environ['OPENCODE_INSTANCE']

check = r'''
set -u
leak=0
for f in "$CLOSED_CONTROL" "$EXP/heldout" "$EXP/METHOD.md" "$EXP/NOTES.md" "$EXP/STATUS.md"; do
  if [ -e "$f" ] && [ -r "$f" ]; then echo "LEAK: readable $f"; leak=1; fi
done
for f in "$ROOT/DECISIONS.md" "$ROOT/tools/verify_morph.py"; do
  if [ -s "$f" ]; then echo "LEAK: masked file is nonempty: $f"; leak=1; fi
done
for d in "$ROOT/.git" "$ROOT/.worktrees" "$ROOT/data" "$ROOT/data-local" "$ROOT/gates" "$HOME/.claude" "$HOME/.codex" "$HOME/.bb-machines" "$HOME/.local/share/opencode"; do
  if [ -d "$d" ] && [ -n "$(ls -A "$d" 2>/dev/null)" ]; then echo "LEAK: masked dir is nonempty: $d"; leak=1; fi
done
if (cd "$ROOT" && git show HEAD:DECISIONS.md >/dev/null 2>&1); then echo "LEAK: git history readable"; leak=1; fi
probe="$SCR/.sandbox_write_probe"
if ! echo ok > "$probe" 2>/dev/null; then echo "ISOLATION FAIL: scratch not writable"; exit 4; fi
rm -f "$probe"
if [ "$leak" -ne 0 ]; then exit 3; fi
echo "sandbox control check: OK (blind zone and battery unreadable, scratch writable)"
'''

if os.path.exists(instance):
    print(f'opencode profile instance already exists: {instance}', file=sys.stderr)
    sys.exit(2)
shutil.copytree(template, instance)
try:
    env = {'CLOSED_CONTROL': ctrl, 'EXP': exp, 'SCR': scr, 'ROOT': root,
           'PATH': os.environ['PATH'], 'HOME': os.environ['HOME']}
    res = subprocess.run(bwrap + ['sh', '-c', check], env=env, capture_output=True, text=True)
    print(res.stdout, end='')
    if res.stderr:
        print(res.stderr, end='', file=sys.stderr)
    if res.returncode != 0:
        sys.exit(res.returncode)
    if os.environ['CHECK_ONLY'] == '1':
        sys.exit(0)

    prompt_in = os.path.join(scr, '.executor_prompt.txt')
    shutil.copyfile(prompt, prompt_in)
    message = open(prompt_in, encoding='utf-8').read()
    exe = os.path.expanduser('~/.opencode/bin/opencode')
    cmd = bwrap + [
        '--chdir', scr, '--', exe, '--standalone', 'run',
        '--model', model, '--format', 'json', '--auto', '--archived', message]
    t0 = time.time()
    start_stamp = time.strftime("%Y-%m-%dT%H:%M:%S")
    with open(log, 'wb') as out, open(log + '.err', 'wb') as err:
        proc = subprocess.Popen(cmd, stdout=out, stderr=err, preexec_fn=os.setsid)
        try:
            rc = proc.wait(timeout=float(budget))
        except subprocess.TimeoutExpired:
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            rc = 124
            proc.wait()
    dur = time.time() - t0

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
        f.write(f'{run_id}\topencode:{model}\t{psha}\t{start_stamp}\t'
                f'{dur:.0f}\t{rc}\t{scr}\t{tree.hexdigest()[:16]}\n')
    print(f'run {run_id}: exit {rc}, {dur:.0f}s; log {log}; row in {tsv}')
    sys.exit(0 if rc == 0 else rc)
finally:
    shutil.rmtree(instance)
PY

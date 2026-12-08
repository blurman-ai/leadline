#!/usr/bin/env python3
"""leadline viewer server (085+160+165): static content + /feedback + /recompute bridge.

Pure visualization/IO: serves viewer files, logs validated POST /feedback clicks to feedback.json,
serves GET /schema from the C++ parameter schema, and forwards POST /recompute requests to the persistent C++ worker
(<build>/tension_viewer_recompute --worker) with memory/timeout guards. No geometry computed here.
Launch: python3 serve.py [PORT] [--host HOST] [--build-dir DIR] (default bind: 127.0.0.1).
"""
import argparse
import functools
import json
import math
import os
import resource
import select
import subprocess
import sys
import threading
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

VIEWER_DIR = os.path.dirname(os.path.abspath(__file__))
FEEDBACK = os.path.join(VIEWER_DIR, "feedback.json")
PRESETS = os.path.join(VIEWER_DIR, "presets.json")
REPO_ROOT = os.path.abspath(os.path.join(VIEWER_DIR, "..", ".."))
MEM_LIMIT_BYTES = 4 * 1024 * 1024 * 1024  # 4 GiB RLIMIT_AS guard
REQUEST_TIMEOUT_S = 15.0
MAX_BODY_BYTES = 64 * 1024
MAX_FEEDBACK_NOTE_CHARS = 2000
FEEDBACK_LOCK = threading.Lock()


def _limit_worker():
    resource.setrlimit(resource.RLIMIT_AS, (MEM_LIMIT_BYTES, MEM_LIMIT_BYTES))


def resolve_build_dir(value):
    if os.path.isabs(value):
        return os.path.normpath(value)
    return os.path.normpath(os.path.join(REPO_ROOT, value))


class RequestError(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status
        self.message = message


class PresetUnavailable(Exception):
    def __init__(self, preset):
        super().__init__(preset["id"])
        self.preset = preset


class RecomputeWorker:
    def __init__(self, build_dir):
        self._build_dir = build_dir
        self._worker_bin = os.path.join(build_dir, "tension_viewer_recompute")
        self._lock = threading.Lock()
        self._proc = None

    def _ensure_started(self):
        if self._proc is not None and self._proc.poll() is None:
            return
        if not os.path.isfile(self._worker_bin):
            raise FileNotFoundError(
                "missing viewer worker binary: "
                + self._worker_bin
                + " — build it with: cmake --build "
                + self._build_dir
                + " --target tension_viewer_recompute"
            )
        self._proc = subprocess.Popen(
            [self._worker_bin, "--worker"],
            cwd=REPO_ROOT,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            bufsize=1,
            preexec_fn=_limit_worker,
        )

    def _reset(self):
        if self._proc is not None:
            try:
                self._proc.kill()
                self._proc.wait(timeout=1.0)
            except Exception:
                pass
            self._proc = None

    def call(self, payload):
        line_in = json.dumps(payload, separators=(",", ":")) + "\n"
        with self._lock:
            self._ensure_started()
            assert self._proc is not None and self._proc.stdin is not None and self._proc.stdout is not None
            try:
                self._proc.stdin.write(line_in)
                self._proc.stdin.flush()
                ready, _, _ = select.select([self._proc.stdout], [], [], REQUEST_TIMEOUT_S)
                if not ready:
                    self._reset()
                    raise TimeoutError("recompute worker timed out")
                out_line = self._proc.stdout.readline()
                if not out_line:
                    self._reset()
                    raise RuntimeError("recompute worker exited unexpectedly")
                return out_line.encode("utf-8")
            except Exception:
                self._reset()
                raise


def read_preset_manifest():
    with open(PRESETS, encoding="utf-8") as f:
        data = json.load(f)
    rows = data.get("presets", []) if isinstance(data, dict) else data
    out = []
    for row in rows:
        if not isinstance(row, dict) or not row.get("id") or not row.get("chart"):
            continue
        item = dict(row)
        chart = item["chart"]
        item["available"] = os.path.isfile(os.path.join(REPO_ROOT, chart))
        out.append(item)
    return {"presets": out}


def _crop_string(crop):
    if not isinstance(crop, list) or len(crop) != 4:
        raise ValueError("preset crop must be [x0,y0,x1,y1]")
    return ",".join(format(float(v), ".17g") for v in crop)


def _finite_number(value, name):
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value):
        raise RequestError(400, name + " must be a finite number")
    return float(value)


def expand_recompute_request(req):
    if not isinstance(req, dict):
        raise RequestError(400, "recompute request must be a JSON object")
    preset_id = req.get("preset")
    if not preset_id:
        return req
    rows = read_preset_manifest()["presets"]
    preset = next((p for p in rows if p["id"] == preset_id), None)
    if preset is None:
        raise RequestError(400, "unknown recompute preset: " + str(preset_id))
    if not preset["available"]:
        raise PresetUnavailable(preset)
    out = dict(req)
    out.pop("preset", None)
    out["chart"] = preset["chart"]
    if "crop" not in out and "crop" in preset:
        try:
            out["crop"] = _crop_string(preset["crop"])
        except (TypeError, ValueError) as exc:
            raise RequestError(500, "bad crop in presets manifest") from exc
    if _finite_number(out.get("holdout", 0.0), "holdout") <= 0.0:
        out["holdout"] = float(preset.get("holdout", 0.0) or 0.0)
    else:
        out["holdout"] = _finite_number(out["holdout"], "holdout")
    return out


def schema_json(leadline_bin):
    proc = subprocess.run(
        [leadline_bin, "params", "--json"],
        cwd=REPO_ROOT,
        check=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=5.0,
    )
    return proc.stdout


def valid_feedback(rec):
    if not isinstance(rec, dict) or not set(rec).issubset({"x", "y", "depth", "note"}):
        return False
    xy = (rec.get("x"), rec.get("y"))
    if any(not isinstance(v, (int, float)) or isinstance(v, bool) or not math.isfinite(v) for v in xy):
        return False
    depth = rec.get("depth", 0.0)
    if not isinstance(depth, (int, float)) or isinstance(depth, bool) or not math.isfinite(depth):
        return False
    note = rec.get("note", "")
    return isinstance(note, str) and len(note) <= MAX_FEEDBACK_NOTE_CHARS


class ViewerServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def __init__(self, address, handler, worker, schema_bin):
        self.worker = worker
        self.schema_bin = schema_bin
        super().__init__(address, handler)


class Handler(SimpleHTTPRequestHandler):
    def end_headers(self):  # noqa: N802 (name is set by base class)
        # No-store on everything: viewer.js/probe_scene.js are rewritten on every export, and a
        # browser-cached copy silently shows the PREVIOUS run — the author sees a stale scene and
        # reports the new code "not working". Correctness of what is on screen beats a cache hit.
        self.send_header("Cache-Control", "no-store, must-revalidate")
        super().end_headers()

    def _read_json_body(self):
        raw_length = self.headers.get("Content-Length")
        if raw_length is None:
            raise RequestError(411, "Content-Length required")
        try:
            length = int(raw_length)
        except ValueError as exc:
            raise RequestError(400, "bad Content-Length") from exc
        if length < 0:
            raise RequestError(400, "bad Content-Length")
        if length > MAX_BODY_BYTES:
            raise RequestError(413, "request body too large")
        body = self.rfile.read(length)
        if len(body) != length:
            raise RequestError(400, "truncated request body")
        try:
            return json.loads(body.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            raise RequestError(400, "bad json") from exc

    def _send_json(self, code, body):
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def _send_error(self, code, message, extra=None):
        payload = {"error": message}
        if extra:
            payload.update(extra)
        self._send_json(code, json.dumps(payload, separators=(",", ":")).encode("utf-8"))

    def do_GET(self):  # noqa: N802 (name is set by base class)
        if self.path.split("?", 1)[0] == "/schema":
            try:
                body = schema_json(self.server.schema_bin)
            except FileNotFoundError:
                self._send_error(503, "missing leadline binary: " + self.server.schema_bin)
                return
            except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as e:
                self._send_error(502, "leadline params --json failed: " + str(e))
                return
            self._send_json(200, body)
            return
        if self.path.split("?", 1)[0] == "/presets.json":
            try:
                body = json.dumps(read_preset_manifest(), separators=(",", ":")).encode("utf-8")
            except (OSError, json.JSONDecodeError) as e:
                self._send_error(500, "bad presets manifest: " + str(e))
                return
            self._send_json(200, body)
            return
        super().do_GET()

    def _handle_feedback(self):
        try:
            rec = self._read_json_body()
        except RequestError as e:
            self._send_error(e.status, e.message)
            return
        if not valid_feedback(rec):
            self._send_error(400, "feedback must be {x,y,depth?,note?} with finite numeric x/y")
            return
        with FEEDBACK_LOCK:
            with open(FEEDBACK, "a", encoding="utf-8") as f:
                f.write(json.dumps(rec, ensure_ascii=False) + "\n")
        self._send_json(200, b'"ok"')

    def _handle_recompute(self):
        try:
            req = expand_recompute_request(self._read_json_body())
        except RequestError as e:
            self._send_error(e.status, e.message)
            return
        except PresetUnavailable as e:
            self._send_error(
                409,
                "preset data missing: " + e.preset["id"],
                {"fetch": e.preset.get("fetch", ""), "source": e.preset.get("source", "")},
            )
            return
        try:
            resp = self.server.worker.call(req)
            code = 422 if resp.lstrip().startswith(b'{"error"') else 200
            self._send_json(code, resp)
        except FileNotFoundError as e:
            self._send_error(503, str(e))
        except TimeoutError as e:
            self._send_error(504, str(e))
        except RuntimeError as e:
            self._send_error(502, str(e))
        except Exception as e:  # noqa: BLE001 — last bridge boundary: report, never drop the connection silently
            self._send_error(500, str(e))

    def do_POST(self):  # noqa: N802 (name is set by base class)
        if self.path == "/feedback":
            self._handle_feedback()
            return
        if self.path == "/recompute":
            self._handle_recompute()
            return
        self.send_error(404)


def parse_args(argv):
    parser = argparse.ArgumentParser(description="leadline local viewer server")
    parser.add_argument("port", nargs="?", type=int, default=int(os.environ.get("PORT", "8777")))
    parser.add_argument("--host", default=os.environ.get("LEADLINE_VIEWER_HOST", "127.0.0.1"))
    parser.add_argument("--build-dir", default=os.environ.get("LEADLINE_BUILD_DIR", "build/debug"))
    return parser.parse_args(argv)


def main(argv=None):
    args = parse_args(sys.argv[1:] if argv is None else argv)
    build_dir = resolve_build_dir(args.build_dir)
    worker = RecomputeWorker(build_dir)
    handler = functools.partial(Handler, directory=VIEWER_DIR)
    server = ViewerServer((args.host, args.port), handler, worker, os.path.join(build_dir, "leadline"))
    print(f"leadline viewer server: http://{args.host}:{args.port}/viewer.html (worker build: {build_dir})", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()

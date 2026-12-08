#!/usr/bin/env python3
"""leadline viewer server (085+160): static content + /feedback + /recompute bridge.

Pure visualization/IO: serves viewer files, logs POST /feedback clicks to feedback.json, and
forwards POST /recompute requests to the persistent C++ Release worker
(build_rel/tension_viewer_recompute --worker) with memory/timeout guards. No geometry computed here.
Launch: python3 serve.py [PORT] (from tools/viewer).
"""
import json
import os
import resource
import select
import subprocess
import sys
import threading
from http.server import HTTPServer, SimpleHTTPRequestHandler

FEEDBACK = "feedback.json"
REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
BUILD_DIR = os.environ.get("LEADLINE_BUILD_DIR", "build_rel")
WORKER_BIN = os.path.join(REPO_ROOT, BUILD_DIR, "tension_viewer_recompute")
LEADLINE_BIN = os.path.join(REPO_ROOT, BUILD_DIR, "leadline")
MEM_LIMIT_BYTES = 4 * 1024 * 1024 * 1024  # 4 GiB RLIMIT_AS guard
REQUEST_TIMEOUT_S = 15.0


def _limit_worker():
    resource.setrlimit(resource.RLIMIT_AS, (MEM_LIMIT_BYTES, MEM_LIMIT_BYTES))


class RecomputeWorker:
    def __init__(self):
        self._lock = threading.Lock()
        self._proc = None

    def _ensure_started(self):
        if self._proc is not None and self._proc.poll() is None:
            return
        if not os.path.isfile(WORKER_BIN):
            raise FileNotFoundError(f"missing Release worker binary: {WORKER_BIN}")
        self._proc = subprocess.Popen(
            [WORKER_BIN, "--worker"],
            cwd=REPO_ROOT,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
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

    def call(self, payload: dict) -> bytes:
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


def schema_json() -> bytes:
    proc = subprocess.run(
        [LEADLINE_BIN, "params", "--json"],
        cwd=REPO_ROOT,
        check=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    return proc.stdout


WORKER = RecomputeWorker()


class Handler(SimpleHTTPRequestHandler):
    def end_headers(self):  # noqa: N802 (name is set by base class)
        # No-store on everything: viewer.js/probe_scene.js are rewritten on every export, and a
        # browser-cached copy silently shows the PREVIOUS run — the author sees a stale scene and
        # reports the new code "not working". Correctness of what is on screen beats a cache hit.
        self.send_header("Cache-Control", "no-store, must-revalidate")
        super().end_headers()

    def _read_json_body(self):
        length = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(length).decode("utf-8")
        return json.loads(body)

    def _send_json(self, code: int, body: bytes):
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):  # noqa: N802 (name is set by base class)
        if self.path == "/schema":
            try:
                self._send_json(200, schema_json())
            except Exception as e:
                self._send_json(500, json.dumps({"error": str(e)}).encode("utf-8"))
            return
        super().do_GET()

    def do_POST(self):  # noqa: N802 (name is set by base class)
        if self.path == "/feedback":
            try:
                rec = self._read_json_body()
            except json.JSONDecodeError:
                self.send_error(400, "bad json")
                return
            with open(FEEDBACK, "a", encoding="utf-8") as f:
                f.write(json.dumps(rec, ensure_ascii=False) + "\n")
            self.send_response(200)
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            self.wfile.write(b"ok")
            return

        if self.path == "/recompute":
            try:
                req = self._read_json_body()
            except json.JSONDecodeError:
                self.send_error(400, "bad json")
                return
            try:
                resp = WORKER.call(req)
                self._send_json(200, resp)
            except TimeoutError as e:
                self._send_json(504, json.dumps({"error": str(e)}).encode("utf-8"))
            except Exception as e:
                self._send_json(500, json.dumps({"error": str(e)}).encode("utf-8"))
            return

        self.send_error(404)


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8777
    HTTPServer(("", port), Handler).serve_forever()


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""leadline viewer server (085): static content + /feedback endpoint (Q1).

Pure visualization/IO: serves viewer files and accepts POST /feedback — click in viewer writes
world coordinates + author's note to feedback.json (one JSON line per click). Agent reads the file and
knows the location exactly. No geometry computed here. Launch: python3 serve.py [PORT] (from tools/viewer).
"""
import json
import sys
from http.server import HTTPServer, SimpleHTTPRequestHandler

FEEDBACK = "feedback.json"


class Handler(SimpleHTTPRequestHandler):
    def end_headers(self):  # noqa: N802 (name is set by base class)
        # No-store on everything: viewer.js/probe_scene.js are rewritten on every export, and a
        # browser-cached copy silently shows the PREVIOUS run — the author sees a stale scene and
        # reports the new code "not working". Correctness of what is on screen beats a cache hit.
        self.send_header("Cache-Control", "no-store, must-revalidate")
        super().end_headers()

    def do_POST(self):  # noqa: N802 (name is set by base class)
        if self.path != "/feedback":
            self.send_error(404)
            return
        length = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(length).decode("utf-8")
        try:
            rec = json.loads(body)
        except json.JSONDecodeError:
            self.send_error(400, "bad json")
            return
        with open(FEEDBACK, "a", encoding="utf-8") as f:
            f.write(json.dumps(rec, ensure_ascii=False) + "\n")
        self.send_response(200)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(b"ok")


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8777
    HTTPServer(("", port), Handler).serve_forever()


if __name__ == "__main__":
    main()

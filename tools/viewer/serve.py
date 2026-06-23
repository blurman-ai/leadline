#!/usr/bin/env python3
"""leadline viewer server (085): статика + эндпоинт /feedback (Q1).

Чистая визуализация/IO: отдаёт файлы вьювера и принимает POST /feedback — клик во вьювере пишет
мировые координаты + заметку автора в feedback.json (по строке-JSON на клик). Агент читает файл и
точно знает место. Никакой геометрии тут не считается. Запуск: python3 serve.py [PORT] (из tools/viewer).
"""
import json
import sys
from http.server import HTTPServer, SimpleHTTPRequestHandler

FEEDBACK = "feedback.json"


class Handler(SimpleHTTPRequestHandler):
    def do_POST(self):  # noqa: N802 (имя задано базовым классом)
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

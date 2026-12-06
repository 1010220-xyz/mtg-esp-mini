#!/usr/bin/env python3
"""Serves the phone page from test/mini-host (the real game code) so it
can be opened in a browser without a board. Usage:
    python3 test/serve.py [port]     then open http://localhost:8080
The /wifi page is board-only and not served here."""
import os
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
host = subprocess.Popen([os.path.join(HERE, "mini-host")], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
lock = threading.Lock()


def ask(path):
    with lock:
        host.stdin.write((path + "\n").encode())
        host.stdin.flush()
        head = host.stdout.readline().decode().split()
        body = host.stdout.read(int(head[2]))
        host.stdout.read(1)
        return int(head[0]), head[1], body


class H(BaseHTTPRequestHandler):
    def send_body(self, code, ctype, body):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):  # noqa: N802
        # firmware upload: accepted like the board does, then "restarts"
        # on version 0.2.0
        if self.path == "/ota/upload":
            n = int(self.headers.get("Content-Length", 0))
            data = self.rfile.read(n)
            if b"update.bin" in data and n > 200:
                ask("/_setver?v=0.2.0")
                return self.send_body(200, "text/plain", b"ok")
            return self.send_body(400, "text/plain", b"no file received")
        self.send_body(404, "text/plain", b"")

    def do_GET(self):  # noqa: N802
        if self.path == "/ota/check":   # the test board is never on home Wi-Fi
            return self.send_body(200, "application/json", b'{"cur":"0.1.0","online":false}')
        code, ctype, body = ask(self.path)
        if code == 404:                 # like the board: anything else goes to the table
            self.send_response(302)
            self.send_header("Location", "/")
            self.end_headers()
            return
        self.send_response(code)
        self.send_header("Content-Type", ctype + ("; charset=utf-8" if ctype.startswith("text/") else ""))
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8080
    print("serving on http://localhost:%d" % port)
    ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()

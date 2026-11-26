#!/usr/bin/env python3
"""Dev-сервер MavkaUI. Запускає застосунок Мавки ОДИН раз; події йдуть у stdin, кадри читаються зі stdout.
Використання: dev_server.py examples/файл.м
MAVKA_CMD (необов'язково) — команда запуску Мавки."""
import os, subprocess, sys, threading, webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer
sys.path.insert(0, os.path.dirname(__file__))
from render import ANSI, render_body

SCRIPT = sys.argv[1]
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
RUN_FILE = os.path.join(ROOT, "dev", ".run.м")
MAVKA_CMD = os.environ.get("MAVKA_CMD", "docker exec -i -w /work mavkaui-dev stdbuf -o0 мавка dev/.run.м").split()
MARKER = "кінець_кадру"
lock = threading.Lock()
proc = None

def start():
    global proc
    os.makedirs(os.path.dirname(RUN_FILE), exist_ok=True)
    lib = os.path.join(ROOT, "mavka-ui", "widgets.mvk")
    lib_text = open(lib, encoding="utf-8").read() + "\n" if os.path.exists(lib) else ""
    with open(SCRIPT, encoding="utf-8") as f, open(RUN_FILE, "w", encoding="utf-8") as o:
        o.write(lib_text + f.read())
    if proc and proc.poll() is None:
        proc.kill()
    proc = subprocess.Popen(MAVKA_CMD, cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, encoding="utf-8", bufsize=1)

def read_frame():
    lines, raw = [], []
    for line in proc.stdout:
        clean = ANSI.sub("", line).rstrip("\r\n")
        if clean.strip() == MARKER:
            return render_body("\n".join(lines))
        lines.append(clean); raw.append(clean)
    return '<div class="unk">Мавка завершилась:<pre>' + "\n".join(raw) + "</pre></div>"

def send(event):
    if proc.poll() is not None:
        return read_frame()
    proc.stdin.write(event + "\n"); proc.stdin.flush()
    return read_frame()

CSS = open(os.path.join(os.path.dirname(__file__), "render.py"), encoding="utf-8").read()
CSS = CSS[CSS.index("<style>"):CSS.index("</style>") + 8].replace("{{", "{").replace("}}", "}")
PAGE = """<!doctype html><meta charset=utf-8><title>MavkaUI</title>""" + CSS + """
<div class=phone id=app>__BODY__</div>
<script>
document.addEventListener('click', async e => {
  const ev = e.target.dataset && e.target.dataset.event;
  if (!ev) return;
  const r = await fetch('/event', {method: 'POST', body: ev});
  document.getElementById('app').innerHTML = await r.text();
});
</script>"""

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def _send(self, body):
        b = body.encode(); self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        with lock:
            start(); self._send(PAGE.replace("__BODY__", read_frame()))
    def do_POST(self):
        ev = self.rfile.read(int(self.headers["Content-Length"])).decode()
        with lock:
            self._send(send(ev))

if __name__ == "__main__":
    srv = HTTPServer(("127.0.0.1", 8765), H)
    print("MavkaUI dev: http://localhost:8765  (Ctrl+C — зупинити)")
    threading.Timer(0.5, lambda: webbrowser.open("http://localhost:8765")).start()
    try: srv.serve_forever()
    except KeyboardInterrupt: pass
    finally:
        if proc and proc.poll() is None: proc.kill()

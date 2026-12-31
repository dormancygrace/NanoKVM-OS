# SPDX-License-Identifier: GPL-3.0-only
"""The recorder's side of browser.js: a small HTTP server on 127.0.0.1 that a NanoKVM tab polls for steps.

GET  /TOKEN/browser.js     the load (with the address of this server)
GET  /TOKEN/step           the next step, {"step": "wait"} while there is none, {"step": "stop"} at the end
POST /TOKEN/result         a step's answer: {"id", "result", "error"}
GET  /TOKEN/files/NAME     a local file served with Range (the image mounted "from the browser")

TOKEN is new for each run (in the console line pgo.py prints), and every request must come from the NanoKVM's own
origin (https://ADDRESS, the Origin header a browser sends): other pages in the browser, which can reach the
loopback address too, get 403 and neither steps, results nor the image. Answers carry CORS and Private Network
Access headers for that origin only: the tab is an https page of the NanoKVM, this server is http on loopback.
"""

import http.server
import json
import os
import queue
import secrets
import subprocess
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent


class Bridge:
    def __init__(self, port=0, origin=None):
        """origin: the NanoKVM page's origin, https://ADDRESS."""
        self.origin = origin
        self.token = secrets.token_urlsafe(24)
        self.steps = queue.Queue()
        self.results = {}
        self.cond = threading.Condition()
        self.files = {}
        self.next_id = 1
        self.seen = 0.0  # the last time the tab asked for a step
        self.stopping = False
        self.tab = None
        bridge = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def allowed(self):
                """The run's token and the NanoKVM's origin; the rest of the path, or None."""
                prefix = '/' + bridge.token + '/'
                if not self.path.startswith(prefix) or self.headers.get('Origin') != bridge.origin:
                    self.send_response(403)
                    self.send_header('Content-Length', '0')
                    self.end_headers()
                    return None
                return '/' + self.path[len(prefix):]

            def cors(self):
                self.send_header('Access-Control-Allow-Origin', bridge.origin)
                self.send_header('Vary', 'Origin')
                self.send_header('Access-Control-Allow-Headers', 'Range, Content-Type')
                self.send_header('Access-Control-Expose-Headers', 'Content-Range, Content-Length')
                self.send_header('Access-Control-Allow-Private-Network', 'true')

            def answer(self, code, body, kind='application/json'):
                data = body if isinstance(body, bytes) else body.encode()
                self.send_response(code)
                self.cors()
                self.send_header('Content-Type', kind)
                self.send_header('Content-Length', str(len(data)))
                self.send_header('Cache-Control', 'no-store')
                self.end_headers()
                self.wfile.write(data)

            def do_OPTIONS(self):
                if self.allowed() is None:
                    return
                self.send_response(204)
                self.cors()
                self.end_headers()

            def do_GET(self):
                path = self.allowed()
                if path is None:
                    return
                if path == '/browser.js':
                    return self.answer(200, (HERE / 'browser.js').read_bytes(), 'text/javascript')
                if path == '/step':
                    # A long poll: the tab waits here, not on its own timers, which Chrome slows to once a minute
                    # in a tab that has been hidden for a while.
                    bridge.seen = time.monotonic()
                    if bridge.stopping:
                        return self.answer(200, '{"step": "stop"}')
                    try:
                        step = bridge.steps.get(timeout=20)
                    except queue.Empty:
                        return self.answer(200, '{"step": "wait"}')
                    bridge.seen = time.monotonic()
                    return self.answer(200, json.dumps(step))
                if path.startswith('/files/'):
                    return self.file(bridge.files.get(path[len('/files/'):]))
                self.answer(404, '{}')

            def file(self, path):
                if not path:
                    return self.answer(404, '{}')
                size = os.path.getsize(path)
                start, end = 0, size - 1
                rng = self.headers.get('Range')
                if rng and rng.startswith('bytes='):
                    a, b = rng[6:].split('-', 1)
                    start, end = int(a), int(b) if b else size - 1
                end = min(end, size - 1)
                self.send_response(206 if rng else 200)
                self.cors()
                self.send_header('Content-Length', str(end - start + 1))
                if rng:
                    self.send_header('Content-Range', f'bytes {start}-{end}/{size}')
                self.end_headers()
                with open(path, 'rb') as f:
                    f.seek(start)
                    left = end - start + 1
                    while left:
                        chunk = f.read(min(left, 1 << 20))
                        if not chunk:
                            break
                        self.wfile.write(chunk)
                        left -= len(chunk)

            def do_POST(self):
                path = self.allowed()
                if path is None:
                    return
                if path != '/result':
                    return self.answer(404, '{}')
                body = json.loads(self.rfile.read(int(self.headers.get('Content-Length', 0))) or b'{}')
                with bridge.cond:
                    bridge.results[body.get('id')] = body
                    bridge.cond.notify_all()
                self.answer(200, '{}')

            def log_message(self, *args):
                pass

        self.server = http.server.ThreadingHTTPServer(('127.0.0.1', port), Handler)
        self.port = self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    @property
    def url(self):
        return f'http://127.0.0.1:{self.port}/{self.token}'

    def console_line(self):
        """What to run in the console of a signed-in NanoKVM tab."""
        return (f"window.__pgoRecorder='{self.url}'; "
                f"fetch('{self.url}/browser.js').then(r => r.text()).then(eval)")

    def wait_for_tab(self, timeout=600):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.seen and time.monotonic() - self.seen < 30:
                return
            time.sleep(0.5)
        raise SystemExit('no NanoKVM tab connected: run the console line in a signed-in tab')

    def open_tab(self, command, timeout=60):
        """Runs command with the console line: it opens the tab and stays until stop() ends it."""
        self.tab = subprocess.Popen([*command, self.console_line()])
        deadline = time.monotonic() + timeout
        while not self.seen:
            if self.tab.poll() is not None:
                raise SystemExit(f'{command[0]} ended with {self.tab.returncode}')
            if time.monotonic() > deadline:
                self.tab.terminate()
                raise SystemExit(f'{command[0]} connected no tab in {timeout} s')
            time.sleep(0.2)

    def serve_file(self, name, path):
        self.files[name] = str(path)
        return f'{self.url}/files/{name}'

    def start(self, step, **args):
        """Queues a step for the tab; returns its id for wait()."""
        sid = self.next_id
        self.next_id += 1
        self.steps.put(dict(args, step=step, id=sid))
        return sid

    def wait(self, sid, timeout):
        with self.cond:
            if not self.cond.wait_for(lambda: sid in self.results, timeout):
                raise SystemExit(f'the tab did not answer step {sid} in {timeout} s')
            r = self.results.pop(sid)
        if r.get('error'):
            raise RuntimeError(r['error'])
        return r.get('result')

    def run(self, step, timeout=None, **args):
        """A step and its answer. timeout: the step's own length (secs) plus a minute, unless given."""
        timeout = timeout or args.get('secs', 0) + 60
        return self.wait(self.start(step, **args), timeout)

    def stop(self):
        self.stopping = True
        time.sleep(3)
        if self.tab:
            self.tab.terminate()
            self.tab.wait(30)
        self.server.shutdown()

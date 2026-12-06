"""Cầu nối HTTP: trình duyệt <-> firmware smartlock.ino chạy trong harness. Đồng hồ firmware chạy theo thời gian thực."""
import os, subprocess, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs, unquote_plus

EXE, PORT = sys.argv[1], int(sys.argv[2])
prefs = os.path.join(os.path.dirname(EXE), 'prefs_ui.bin')
if os.path.exists(prefs): os.remove(prefs)
p = subprocess.Popen([EXE], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env={**os.environ, 'PREFS_FILE': prefs})
lock = threading.Lock()
down = {'on': False}

def unesc(x):
    out, i = [], 0
    while i < len(x):
        if x[i] == '\\' and i + 1 < len(x): out.append('\n' if x[i+1] == 'n' else x[i+1]); i += 2
        else: out.append(x[i]); i += 1
    return ''.join(out)

def cmd(c):
    with lock:
        p.stdin.write(c + '\n'); p.stdin.flush(); out = []
        while True:
            l = p.stdout.readline().rstrip('\n')
            if l == 'OK': return out
            out.append(l)

def ticker():
    while True:
        time.sleep(0.02); cmd('tick 20')
threading.Thread(target=ticker, daemon=True).start()

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def reply(self, code, body, ctype):
        b = body.encode(); self.send_response(code); self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def fw(self, method, path, q=''):
        line = cmd(f'req {method} {path} {q}')[0]
        _, code, body = line.split(' ', 2)
        ctype = 'text/html; charset=utf-8' if path in ('/', '/screen') else 'application/json'
        self.reply(int(code), unesc(body), ctype)
    def do_GET(self):
        u = urlparse(self.path); qs = parse_qs(u.query)
        if u.path == '/__gpio': cmd(f"gpio {qs['pin'][0]} {qs['v'][0]}"); return self.reply(200, 'ok', 'text/plain')
        if u.path == '/__tick': cmd(f"tick {qs['ms'][0]}"); return self.reply(200, 'ok', 'text/plain')
        if u.path == '/__down': down['on'] = qs['on'][0] == '1'; return self.reply(200, 'ok', 'text/plain')
        if down['on']: return self.reply(503, 'down', 'text/plain')
        self.fw('GET', u.path)
    def do_POST(self):
        if down['on']: return self.reply(503, 'down', 'text/plain')
        n = int(self.headers.get('Content-Length', 0)); body = self.rfile.read(n).decode()
        self.fw('POST', urlparse(self.path).path, body)

ThreadingHTTPServer(('127.0.0.1', PORT), H).serve_forever()

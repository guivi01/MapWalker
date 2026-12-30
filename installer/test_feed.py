"""Exercise the built Windows client's update routing without launching Setup."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import os
import re
import subprocess
import tempfile
import threading


root = Path(__file__).resolve().parents[1]
version = re.search(r'#define MAPWALKER_VERSION "([^"]+)"', (root / 'version.h').read_text())[1]
exe = root / 'build/Release/MapWalker.exe'
msi = root / 'build/dist' / f'MapWalker-{version}-x64.msi'
package = msi.read_bytes()
manifest = Path(str(msi) + '.txt').read_bytes()
latest = '/downloads/latest.txt'
download = '/downloads/' + msi.name
files = {latest: manifest, download: package}
requests = []


class Feed(BaseHTTPRequestHandler):
    def do_GET(self):
        requests.append(self.path)
        if self.path not in files:
            self.send_error(404)
            return
        body = files[self.path]
        self.send_response(200)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)


def check(expected, success):
    requests.clear()
    result = subprocess.run([exe, '--test-update-feed'], env=env, timeout=30, capture_output=True)
    if requests != expected or (result.returncode == 0) != success:
        raise RuntimeError((requests, result.returncode, result.stdout, result.stderr))


with tempfile.TemporaryDirectory() as folder, ThreadingHTTPServer(('127.0.0.1', 8787), Feed) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    env = dict(os.environ, LOCALAPPDATA=folder)
    env.pop('MAPWALKER_SERVER', None)
    saved = Path(folder) / 'MapWalker-server.txt'
    origin = 'http://127.0.0.1:8787'
    saved.write_text(origin + '\n')
    check([latest, download], True)
    saved.write_text('invalid/path')
    env['MAPWALKER_SERVER'] = origin
    check([latest, download], True)
    files[download] = bytes([package[0] ^ 1]) + package[1:]
    check([latest, download], False)
    files[latest] = manifest[:-2] + (b'1' if manifest[-2:-1] == b'0' else b'0') + b'\n'
    check([latest], False)
    del files[latest]
    check([latest], False)
    server.shutdown()
print('Saved server, environment override, package integrity, signature and missing feed passed.')

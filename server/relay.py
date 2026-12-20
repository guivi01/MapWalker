"""MapWalker private room relay. Run behind an HTTPS reverse proxy on Linux."""
import argparse
from dataclasses import dataclass, field
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import secrets
import socket
import struct
import threading
import time

VERSION = "1.5.0"
ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
TIMEOUT = 15
MAX_ROOMS = 64


@dataclass
class Peer:
    seen: float
    key: bytes = field(default_factory=lambda: secrets.token_bytes(32))
    serial: bytes = field(default_factory=lambda: secrets.token_bytes(4))
    data: bytes = b""
    next_tick: float = 0


class Rooms:
    def __init__(self):
        self.rooms = {}
        self.lock = threading.Lock()

    def expire(self, now):
        for code, slots in list(self.rooms.items()):
            if now - slots[0].seen > TIMEOUT:
                del self.rooms[code]
                continue
            for i in range(1, 4):
                if slots[i] and now - slots[i].seen > TIMEOUT:
                    slots[i] = None

    def exchange(self, path, body):
        # No socket I/O while locked. Never queue stale frames for slow peers.
        with self.lock:
            now = time.monotonic()
            if path in ("/v1/create", "/v1/join"):
                self.expire(now)
                if path == "/v1/create":
                    if body:
                        return 400, b""
                    if len(self.rooms) >= MAX_ROOMS:
                        return 503, b""
                    while True:
                        code = bytes(secrets.choice(ALPHABET.encode()) for _ in range(10))
                        if code not in self.rooms:
                            break
                    slots = self.rooms[code] = [None] * 4
                else:
                    code = body
                    slots = self.rooms.get(code)
                    if not slots:
                        return 404, b""
                if None not in slots:
                    return 409, b""
                seat = slots.index(None)
                slots[seat] = Peer(now)
                return 200, code + bytes([seat]) + slots[seat].key
            if path not in ("/v1/sync", "/v1/leave") or len(body) < 43:
                return 400, b""
            code, seat, key = body[:10], body[10], body[11:43]
            slots = self.rooms.get(code)
            if not slots or seat >= 4 or not slots[seat]:
                return 410, b""
            peer = slots[seat]
            if (not secrets.compare_digest(key, peer.key) or
                    now - slots[0].seen > TIMEOUT or now - peer.seen > TIMEOUT):
                return 410, b""
            if path == "/v1/leave":
                if seat == 0:
                    del self.rooms[code]
                else:
                    slots[seat] = None
                return 200, b""
            if seat and len(body) > 43 + 128:
                return 413, b""
            if now < peer.next_tick:
                return 429, b""
            peer.next_tick = now + .015
            peer.seen, peer.data = now, body[43:]
            result = bytearray()
            for i, other in enumerate(slots):
                if other and i != seat and now - other.seen <= TIMEOUT:
                    result.extend(struct.pack("<B4sH", i, other.serial, len(other.data)))
                    result.extend(other.data)
            return 200, bytes(result)


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def setup(self):
        super().setup()
        self.connection.settimeout(8)
        self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)

    def log_message(self, *args):
        pass

    def end_headers(self):
        self.send_header("X-MapWalker-Relay", VERSION)
        super().end_headers()

    def do_POST(self):
        sizes = self.headers.get_all("Content-Length", [])
        if (len(sizes) != 1 or not sizes[0].isascii() or not sizes[0].isdigit()
                or len(sizes[0]) > 5 or int(sizes[0]) > 8235 or "Transfer-Encoding" in self.headers):
            self.send_error(400)
            return
        body = self.rfile.read(int(sizes[0]))
        if len(body) != int(sizes[0]):
            self.close_connection = True
            return
        status, data = self.server.state.exchange(self.path, body)
        self.send_response(status)
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


class Relay(ThreadingHTTPServer):
    request_queue_size = 128

    def __init__(self, address):
        self.state = Rooms()
        self.workers = threading.BoundedSemaphore(MAX_ROOMS * 4 + 32)
        super().__init__(address, Handler)

    def process_request(self, request, address):
        if not self.workers.acquire(False):
            self.shutdown_request(request)
            return
        super().process_request(request, address)

    def process_request_thread(self, request, address):
        try:
            super().process_request_thread(request, address)
        finally:
            self.workers.release()

    def service_actions(self):
        with self.state.lock:
            self.state.expire(time.monotonic())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--bind", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8787)
    args = parser.parse_args()
    with Relay((args.bind, args.port)) as server:
        print(f"MapWalker relay {VERSION} listening on", server.server_address, flush=True)
        server.serve_forever()

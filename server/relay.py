"""MapWalker public plaza and private room relay."""
import argparse
from dataclasses import dataclass, field
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import secrets
import socket
import struct
import threading
import time

VERSION = "1.8.0"
ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
TIMEOUT = 15
MAX_ROOMS = 64
MAX_AUDIO = 4800  # 150 ms of 16 kHz mono signed PCM16
CHUNK = 65536
MAX_CHARACTER = 5_000_000
MODEL_BUDGET = 192 * 1024 * 1024


def nearby(a, b):
    # Version 3 avatar prefix, shared with Online::Avatar::transfer.
    if len(a) < 16 or len(b) < 16:
        return False
    va, ra, x, z = struct.unpack_from("<IIff", a)
    vb, rb, u, v = struct.unpack_from("<IIff", b)
    if not (va == vb == 0x4d570003 and ra == rb and (x-u)**2 + (z-v)**2 < 25**2):
        return False
    # A travel tag in the three unused lobby action counters identifies
    # the exact destination even when two projected positions coincide.
    def destination(frame):
        if len(frame) >= 39:
            north, east, tag = struct.unpack_from("<III", frame, 27)
            if tag == 100_000_000:
                return north, east
        return None

    return destination(a) == destination(b)


@dataclass
class Peer:
    seen: float
    key: bytes = field(default_factory=lambda: secrets.token_bytes(32))
    serial: bytes = field(default_factory=lambda: secrets.token_bytes(4))
    data: bytes = b""
    next_tick: float = 0
    listening: bool = False
    audio: dict = field(default_factory=dict)
    model: bytearray = field(default_factory=bytearray)
    total: int = 0
    revision: bytes = bytes(4)
    next_asset: float = 0

    def character(self, slots, data, now):
        # Asset traffic never refreshes a seat or consumes a game tick.
        if now < self.next_asset:
            return 429, b""
        self.next_asset = now + .01
        if data == b"L":
            return 200, b"".join(
                p.serial + p.revision + struct.pack("<I", p.total)
                if p and now-p.seen <= TIMEOUT and p.total == len(p.model)
                else bytes(12) for p in slots)
        if data[:1] == b"P" and len(data) >= 9:
            total, offset = struct.unpack_from("<II", data, 1)
            chunk = data[9:]
            if (total > MAX_CHARACTER or offset > total or
                    len(chunk) != min(CHUNK, total-offset) or
                    (total and not offset and chunk[:4] != b"MWC1")):
                return 400, b""
            if offset == 0:
                self.model = bytearray()
                self.total = total
                self.revision = secrets.token_bytes(4)
            if total != self.total or offset != len(self.model):
                return 409, b""
            self.model.extend(chunk)
            return 200, b""
        if data[:1] == b"G" and len(data) == 14:
            seat, serial, revision, offset = struct.unpack_from("<B4s4sI", data, 1)
            p = slots[seat] if seat < 4 else None
            if (not p or p.serial != serial or p.revision != revision or
                    now-p.seen > TIMEOUT or not offset < p.total == len(p.model)):
                return 404, b""
            return 200, bytes(p.model[offset:offset+CHUNK])
        return 400, b""


class Rooms:
    def __init__(self):
        self.rooms = {}
        self.plazas = {}  # room code -> public map centre, in microdegrees
        self.parties = set()
        self.lock = threading.Lock()

    def expire(self, now):
        for code, slots in list(self.rooms.items()):
            public = code in self.plazas
            if not public and now - slots[0].seen > TIMEOUT:
                del self.rooms[code]
                self.parties.discard(code)
                continue
            for i in range(0 if public else 1, 4):
                if slots[i] and now - slots[i].seen > TIMEOUT:
                    slots[i] = None
            if public and not any(slots):
                del self.plazas[code]
                del self.rooms[code]

    def exchange(self, path, body):
        # No socket I/O while locked. Never queue stale frames for slow peers.
        with self.lock:
            now = time.monotonic()
            if path in ("/v1/create", "/v1/join", "/v1/plaza"):
                self.expire(now)
                if path == "/v1/join":
                    party = body.startswith(b"party:")
                    code = body[6:] if party else body
                    slots = self.rooms.get(code)
                    if not slots or code in self.plazas or party != (code in self.parties):
                        return 404, b""
                else:
                    code = None
                    if path == "/v1/plaza":
                        if len(body) not in (0, 8):
                            return 400, b""
                        centre = struct.unpack("<ii", body) if body else (28488871, -16316197)
                        if abs(centre[0]) >= 89900000 or abs(centre[1]) >= 180000000:
                            return 400, b""
                        code = min((c for c, location in self.plazas.items()
                                    if location == centre and None in self.rooms[c]),
                                   key=lambda c: self.rooms[c].count(None), default=None)
                    elif body not in (b"", b"party"):
                        return 400, b""
                if code is None:
                    if len(self.rooms) >= MAX_ROOMS:
                        return 503, b""
                    while True:
                        code = bytes(secrets.choice(ALPHABET.encode()) for _ in range(10))
                        if code not in self.rooms:
                            break
                    self.rooms[code] = [None] * 4
                    if path == "/v1/plaza":
                        self.plazas[code] = centre
                    elif body == b"party":
                        self.parties.add(code)
                slots = self.rooms[code]
                if None not in slots:
                    return 409, b""
                seat = slots.index(None)
                slots[seat] = Peer(now)
                return 200, code + bytes([seat]) + slots[seat].key
            talk = path == "/v1/talk"
            if path not in ("/v1/sync", "/v1/leave", "/v1/talk", "/v1/character") or len(body) < 43:
                return 400, b""
            code, seat, key = body[:10], body[10], body[11:43]
            slots = self.rooms.get(code)
            if not slots or seat >= 4 or not slots[seat]:
                return 410, b""
            peer = slots[seat]
            public = code in self.plazas
            if (not secrets.compare_digest(key, peer.key) or
                    (not public and now - slots[0].seen > TIMEOUT) or now - peer.seen > TIMEOUT):
                return 410, b""
            if path == "/v1/leave":
                slots[seat] = None
                if (not public and seat == 0) or not any(slots):
                    del self.rooms[code]
                    self.plazas.pop(code, None)
                    self.parties.discard(code)
                return 200, b""
            data = body[43:]
            if path == "/v1/character":
                # Reserve the declared length for unfinished transfers too.
                if len(data) >= 9 and data[0:1] == b"P" and data[5:9] == bytes(4):
                    total, = struct.unpack_from("<I", data, 1)
                    reserved = sum(p.total for room in self.rooms.values()
                                   for p in room if p and p is not peer)
                    if total <= MAX_CHARACTER and reserved + total > MODEL_BUDGET:
                        return 503, b""
                return peer.character(slots, data, now)
            samples = b""
            if talk:
                if len(data) < 2:
                    return 400, b""
                size, = struct.unpack_from("<H", data)
                samples, data = data[2+size:], data[2:2+size]
                if len(data) != size or len(samples) % 2 or len(samples) > MAX_AUDIO:
                    return 400, b""
            if len(data) > (128 if public or seat else 8192):
                return 413, b""
            if now < peer.next_tick:
                return 429, b""
            peer.next_tick = now + .015
            peer.seen, peer.data, peer.listening = now, data, talk
            voices = bytearray()
            result = bytearray()
            for i, other in enumerate(slots):
                if other and i != seat and now - other.seen <= TIMEOUT:
                    result.extend(struct.pack("<B4sH", i, other.serial, len(other.data)))
                    result.extend(other.data)
                    if not (talk and other.listening and
                            (code in self.parties or nearby(data, other.data))):
                        other.audio.pop(seat, None)
                        continue
                    if samples:
                        # A slow receiver gets only recent audio from the same occupant.
                        previous = other.audio.get(seat, None)
                        tail = b""
                        if previous and previous[0] == peer.serial and now - previous[1] < .15:
                            tail = previous[2]
                        other.audio[seat] = (peer.serial, now, (tail + samples)[-MAX_AUDIO:])
                    pending = peer.audio.get(i)
                    if pending and pending[0] == other.serial and now - pending[1] < .20:
                        voices.extend(struct.pack("<BH", i, len(pending[2])))
                        voices.extend(pending[2])
            peer.audio.clear()
            if talk:
                return 200, struct.pack("<H", len(result)) + result + voices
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
        self.send_header("X-MapWalker-Voice", "1")
        self.send_header("X-MapWalker-Characters", "1")
        super().end_headers()

    def do_POST(self):
        sizes = self.headers.get_all("Content-Length", [])
        limit = {"/v1/talk": 8237 + MAX_AUDIO, "/v1/character": 52 + CHUNK}.get(self.path, 8235)
        if (len(sizes) != 1 or not sizes[0].isascii() or not sizes[0].isdigit()
                or len(sizes[0]) > 5 or int(sizes[0]) > limit or "Transfer-Encoding" in self.headers):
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
        self.workers = threading.BoundedSemaphore(MAX_ROOMS * 8 + 32)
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

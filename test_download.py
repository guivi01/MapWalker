"""Check the actual HTTP client, XML importer and offline replay without public traffic."""
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from tempfile import TemporaryDirectory
from threading import Thread
from urllib.parse import parse_qs, urlsplit
import json
import re
import struct
import zlib
import os
import subprocess
import sys


class MapHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.endswith(".png"):
            # (0,0) is exactly on a four-tile corner. Left and right
            # elevations differ to exercise interpolation across the seam.
            x = int(self.path.split("/")[-2])
            def chunk(name, data):
                return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
            row = bytes([0]) + bytes([128, 20 if x in (4095, 255) else 50, 128]) * 256
            body = (bytes.fromhex("89504e470d0a1a0a") +
                    chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 2, 0, 0, 0)) +
                    chunk(b"IDAT", zlib.compress(row * 256)) + chunk(b"IEND", b""))
            self.send_response(200)
            self.end_headers()
            self.wfile.write(body)
            return
        params = parse_qs(urlsplit(self.path).query)
        assert params["limit"] == ["4"]
        query = params["q"][0]
        if query == "12 A & B, London" and not getattr(self.server, "search_retried", False):
            self.server.search_retried = True
            self.send_error(503)
            return
        results = []
        if query == "12 A & B, London":
            results = [
                {"properties": {"name": "Missing coordinates"}},
                {"properties": {"housenumber": "12", "street": "A & B", "city": "London"},
                 "geometry": {"coordinates": [-0.25, 51.5]}},
                {"properties": {"name": "Second match", "country": "Canada"},
                 "geometry": {"coordinates": [-81, 43]}}
            ]
        self.send_response(200)
        self.end_headers()
        body = json.dumps({"type": "FeatureCollection", "features": results})
        self.wfile.write(b"not JSON" if query == "invalid" else body.encode())

    def do_POST(self):
        data = self.rfile.read(int(self.headers["Content-Length"]))
        query = parse_qs(data.decode())["data"][0]
        assert "way[aeroway=runway]" in query and "way[aeroway=taxiway]" in query
        assert "way[natural=coastline]" in query
        bounds = re.search(r"way\[building\]\(([^)]+)\)", query)
        south, west, north, east = map(float, bounds[1].split(","))
        if self.path == "/missing":
            self.server.missing = getattr(self.server, "missing", 0) + 1
            self.send_error(404)
            return
        if self.path in ("/truncated", "/incomplete") and "node[entrance]" in query:
            self.send_response(200)
            if self.path == "/truncated":
                self.send_header("Content-Length", "1000")
            self.end_headers()
            self.wfile.write(b'<osm><remark>runtime error: timeout</remark></osm>')
            return
        if west > 0:
            assert abs((west+east)*.5*111320-500) < .1 and abs(north+south) < 1e-6
            self.server.neighbours = getattr(self.server, "neighbours", 0) + 1
            if self.server.neighbours == 1:
                self.send_error(503)
                return
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b'<osm version="0.6"/>')
            return
        assert "way[building]" in query and query.endswith("out geom;")
        assert 'way["building:part"]' in query
        if not getattr(self.server, "retried", False):
            assert "rel[building]" in query and "node[entrance]" in query
            self.server.retried = True
            self.send_error(504)
            return
        assert "rel[building]" not in query
        self.send_response(200)
        self.end_headers()
        self.wfile.write(b'''<osm version="0.6">
          <way id="1"><nd ref="2" lat="0" lon="0"/>
            <nd ref="3" lat="0.001" lon="0"/>
            <tag k="highway" v="residential"/></way></osm>''')


with TemporaryDirectory() as directory:
    with HTTPServer(("127.0.0.1", 0), MapHandler) as server:
        env = dict(os.environ, MAPWALKER_TERRARIUM="offline", MAPWALKER_OVERPASS=f"http://127.0.0.1:{server.server_port}/api/interpreter")
        command = [str(Path(sys.argv[1]).resolve()), "--fetch", "0", "0"]
        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        result = subprocess.check_output(command, cwd=directory, env=env)
        assert b"LIVE" in result and b"roads 1" in result
        assert b"Terrain flat" in result
        env["MAPWALKER_TERRARIUM"] = f"http://127.0.0.1:{server.server_port}/terrain"
        result = subprocess.check_output(command, cwd=directory, env=env)
        assert b"Terrain DEM   metres 20.5 to 50.5" in result
        assert len(list(Path(directory, "maps").glob("*.png"))) == 4
        flight = [command[0], "--check-flight-terrain", "0", "0"]
        regional = subprocess.check_output(flight, cwd=directory, env=env)
        assert b"Regional elevations 20.5 to 50.5" in regional
        assert b"80000 m" in regional
        assert len(list(Path(directory, "maps").glob("9-*.png"))) == 4
        traverse = [command[0], "--check-stream", "0", "0"]
        assert b"round trip passed" in subprocess.check_output(traverse, cwd=directory, env=env)
        assert server.neighbours == 2
        cached_map = Path(directory, "maps", "0.000000, 0.000000.v2.xml")
        for scenario in ("truncated", "incomplete", "missing"):
            cached_map.write_bytes(b"<osm><way")
            env["MAPWALKER_OVERPASS"] = f"http://127.0.0.1:{server.server_port}/{scenario}"
            result = subprocess.run(command, cwd=directory, env=env, capture_output=True, timeout=10)
            if scenario == "missing":
                assert result.returncode != 0 and b"404" in result.stderr and server.missing == 1
                assert cached_map.read_bytes() == b"<osm><way"
            else:
                assert result.returncode == 0 and b"LIVE" in result.stdout
                assert b"highway" in cached_map.read_bytes()
                assert not list(cached_map.parent.glob("*.part"))
                valid = cached_map.read_bytes()
        cached_map.write_bytes(valid)
        server.shutdown()
    assert b"round trip passed" in subprocess.check_output(traverse, cwd=directory, env=env)
    assert subprocess.check_output(flight, cwd=directory, env=env) == regional
    cached = subprocess.check_output(command, cwd=directory, env=env)
    assert b"SAVED" in cached and b"Terrain DEM" in cached

    with HTTPServer(("127.0.0.1", 0), MapHandler) as server:
        env["MAPWALKER_PHOTON"] = f"http://127.0.0.1:{server.server_port}/api/"
        Thread(target=server.serve_forever, daemon=True).start()

        def search(query):
            return subprocess.run([command[0], "--search", query], cwd=directory,
                                  env=env, capture_output=True, text=True, timeout=5)

        found = search("12 A & B, London")
        assert server.search_retried
        assert found.returncode == 0 and found.stdout.splitlines() == [
            "12 A & B | London | 51.500000, -0.250000",
            "Second match | Canada | 43.000000, -81.000000"
        ]
        empty = search("no matches")
        assert empty.returncode == 0 and not empty.stdout
        assert search("invalid").returncode != 0
        server.shutdown()

import http.client
import struct
import threading
import time
import unittest
from unittest.mock import patch

from relay import Relay, TIMEOUT, VERSION, CHUNK, MAX_CHARACTER, nearby


class TestRooms(unittest.TestCase):
    def setUp(self):
        self.server = Relay(("127.0.0.1", 0))
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        self.client = http.client.HTTPConnection(*self.server.server_address, timeout=3)
        self.addCleanup(self.client.close)

    def post(self, action, body=b"", expected=200):
        self.client.request("POST", "/v1/" + action, body)
        response = self.client.getresponse()
        self.assertEqual(response.status, expected)
        self.assertEqual(response.getheader("X-MapWalker-Relay"), VERSION)
        return response.read()

    @patch("relay.MODEL_BUDGET", CHUNK+1)
    def test_model_budget(self):
        first = self.post("create")
        second = self.post("create")
        start = b"P" + struct.pack("<II", CHUNK+1, 0) + b"MWC1" + bytes(CHUNK-4)
        self.post("character", first + start)
        self.post("character", second + start, 503)
        self.post("leave", first)
        self.post("character", second + start)

    def test_character_sharing(self):
        owner = self.post("create")
        outsider = self.post("create")
        guests = [self.post("join", owner[:10]) for _ in range(3)]

        def asset(ticket, data, status=200):
            time.sleep(.015)
            return self.post("character", ticket + data, status)

        def upload(total, offset, chunk):
            return b"P" + struct.pack("<II", total, offset) + chunk

        start = b"MWC1" + bytes(CHUNK-4)
        asset(owner, upload(MAX_CHARACTER+1, 0, start), 400)
        asset(owner, upload(CHUNK+2, 0, start))
        self.assertEqual(asset(guests[0], b"L")[:12], bytes(12))
        asset(owner, upload(CHUNK+2, CHUNK, b"ok"))
        entry = asset(guests[0], b"L")[:12]
        self.assertEqual(struct.unpack_from("<I", entry, 8)[0], CHUNK+2)
        read = b"G\0" + entry[:8]
        for guest in guests:
            self.assertEqual(asset(guest, read + bytes(4)), start)
            self.assertEqual(asset(guest, read + struct.pack("<I", CHUNK)), b"ok")
        asset(outsider, read + bytes(4), 404)
        asset(owner[:11] + outsider[11:], b"L", 410)
        asset(owner, upload(4, 0, b"MWC1"))
        asset(guests[0], read + bytes(4), 404)
        asset(owner, upload(0, 0, b""))
        self.assertEqual(asset(guests[0], b"L")[8:12], bytes(4))

    def test_plaza_location(self):
        first = self.post("plaza")
        cathedral = self.post("plaza", struct.pack("<ii", 28488871, -16316197))
        london = self.post("plaza", struct.pack("<ii", 51511500, -128000))
        self.assertEqual(first[:10], cathedral[:10])
        self.assertNotEqual(first[:10], london[:10])
        self.post("plaza", struct.pack("<ii", 91000000, 0), 400)

    def test_party_voice(self):
        host = self.post("create", b"party")
        self.post("join", host[:10], 404)
        guest = self.post("join", b"party:" + host[:10])
        self.assertEqual(len(self.post("character", guest + b"L")), 48)
        pcm = bytes(320)
        self.post("talk", guest + bytes(2))
        self.post("talk", host + bytes(2) + pcm)
        time.sleep(.02)
        frame = struct.pack("<HIIff", 16, 0x4d570003, 1, 150, 150)
        self.assertTrue(self.post("talk", guest + frame).endswith(pcm))
        self.post("leave", host)
        self.assertFalse(self.server.state.parties)

    def test_public_plaza(self):
        self.post("plaza", b"unexpected", 400)
        visitors = [self.post("plaza") for _ in range(5)]
        first, second, third, fourth, overflow = visitors
        self.assertEqual([v[10] for v in visitors], [0, 1, 2, 3, 0])
        self.assertEqual(first[:10], fourth[:10])
        self.assertNotEqual(first[:10], overflow[:10])
        self.post("join", first[:10], 404)
        self.assertEqual(len(self.post("character", first + b"L")), 48)
        self.post("sync", first + bytes(129), 413)
        self.post("leave", first)
        self.post("sync", second + b"still here")
        self.assertIn(b"still here", self.post("sync", third))
        replacement = self.post("plaza")
        self.assertEqual(first[:11], replacement[:11])
        self.post("sync", first, 410)
        with self.server.state.lock:
            state = self.server.state
            state.rooms[replacement[:10]][0].seen -= TIMEOUT + 1
            state.expire(time.monotonic())
        self.post("sync", replacement, 410)
        self.assertIn(b"still here", self.post("sync", fourth))
        for ticket in (second, third, fourth, overflow):
            self.post("leave", ticket)
        self.assertFalse(state.plazas)
        self.assertFalse(state.rooms)

    def test_room_isolation(self):
        first = self.post("create")
        second = self.post("create")
        guest = self.post("join", first[:10])
        self.post("sync", first + b"world")
        self.assertEqual(self.post("sync", second + b"another world"), b"")
        data = self.post("sync", guest + b"player")
        self.assertEqual(data[0], 0)
        self.assertEqual(data[5:], b"\x05\x00world")
        self.assertNotIn(first[11:], data)
        self.post("sync", first[:11] + guest[11:], 410)
        self.post("leave", guest)
        self.post("sync", guest, 410)
        replacement = self.post("join", first[:10])
        self.assertNotEqual(guest, replacement)
        self.post("leave", guest, 410)
        self.post("leave", first)
        self.post("sync", replacement, 410)
        self.post("join", first[:10], 404)

    def test_lobby_destinations(self):
        prefix = struct.pack("<IIffffBBB", 0x4d570003, 1, 0, 0, 0, 1, 0, 0, 0)
        trip = prefix + struct.pack("<III", 1, 2, 100_000_000)
        self.assertTrue(nearby(trip, trip))
        self.assertFalse(nearby(trip, prefix + struct.pack("<III", 1, 3, 100_000_000)))
        self.assertFalse(nearby(trip, prefix + bytes(12)))
        self.assertTrue(nearby(prefix + bytes(12), prefix + struct.pack("<III", 5, 9, 2)))

    def test_proximity_voice(self):
        host = self.post("create")
        guest = self.post("join", host[:10])
        far = self.post("join", host[:10])
        legacy = self.post("join", host[:10])
        self.post("sync", legacy + b"legacy")
        pcm = b"\x00\xff"*320

        def talk(ticket, x=0, z=0, samples=b"", match=1):
            time.sleep(.017)
            frame = struct.pack("<HIIff", 16, 0x4d570003, match, x, z)
            response = self.post("talk", ticket + frame + samples)
            size, = struct.unpack_from("<H", response)
            self.assertIn(b"legacy", response[2:2+size])
            return response[2+size:]

        talk(guest, 3, 4)
        talk(far, 15, 20)
        self.assertEqual(talk(host, samples=pcm), b"")
        self.assertEqual(talk(guest, 3, 4), struct.pack("<BH", 0, len(pcm)) + pcm)
        self.assertEqual(talk(guest, 3, 4), b"")
        self.assertEqual(talk(far, 15, 20), b"")
        talk(host, samples=pcm)
        self.assertEqual(talk(guest, 26), b"")
        talk(guest)
        talk(host, samples=pcm)
        self.assertEqual(talk(guest, match=2), b"")
        self.assertNotIn(pcm, self.post("sync", legacy + b"legacy"))
        self.post("talk", guest + bytes(3), 400)
        self.post("talk", guest + bytes(4804), 400)
        self.post("talk", guest + struct.pack("<H", 129) + bytes(129), 413)

    def test_limits_and_expiry(self):
        host = self.post("create")
        guests = [self.post("join", host[:10]) for _ in range(3)]
        self.assertEqual([t[10] for t in guests], [1, 2, 3])
        self.post("join", host[:10], 409)
        self.post("sync", guests[0]+bytes(129), 413)
        self.post("sync", host+bytes(8193), 400)
        with self.server.state.lock:
            self.server.state.expire(time.monotonic()+TIMEOUT+1)
        self.post("sync", host, 410)


if __name__ == "__main__":
    unittest.main()

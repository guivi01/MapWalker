import http.client
import threading
import time
import unittest

from relay import Relay, TIMEOUT, VERSION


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

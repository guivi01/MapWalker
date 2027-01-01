# MapWalker Linux relay 1.8.0

One Linux machine can serve public plazas and private four-player rooms. The
Windows games initiate outbound HTTPS connections. Players do not need port
forwarding, a VPN, a static IP or a separate server download.

## Public deployment

Use a Linux VPS with Docker Engine and the Docker Compose plugin. Choose a
region near your players. This configuration assumes ports 80 and 443 are
available and the server has a public IP.

1. Point a DNS name such as `play.example.org` at the server. If you have an
   AAAA record, ensure it reaches this server over IPv6 as well.
2. Allow inbound TCP 80 and 443 on the **server** in both the provider and OS
   firewalls. Keep 8787 private. Caddy handles HTTPS and certificate renewal.
3. Copy the repository's `server/` directory to the VPS. From the directory containing
   `compose.yaml`, run these commands with your own hostname, without a
   scheme, port or path.

```sh
printf 'MAPWALKER_DOMAIN=%s\n' play.example.org > .env
docker compose config --quiet
docker compose up --build -d
docker compose ps
docker compose logs --tail=50 https relay
```

4. From another computer, verify the relay answers over HTTPS. The following
   request uses an invalid room code. Expect HTTP 404 with an empty body and the `X-MapWalker-Relay: 1.8.0` response header.

```sh
curl -i --data-binary '0000000000' https://play.example.org/v1/join
```

5. Have each player press **L** and choose **Server** in the game library.
   Enter your hostname and choose **Save & join**. The game checks the relay
   using the invalid code above, saves the address and joins its public lobby.
   For a private match choose **Private rooms** and **Create survival game**.
   Share **Copy invite** privately. Friends paste it under **Join a friend**
   and select **Join room**. The host clicks **Start match** when ready.

The default is `mapwalker.guivi.one`. Choose **Use default** and **Save & join**
to restore it. A nonempty `MAPWALKER_SERVER` overrides the saved choice at
startup. To test locally, run `python -B server/relay.py` from the repository
root and enter `http://127.0.0.1:8787` on the same computer. Remote connections
require HTTPS. Windows checks the same server for `/downloads/latest.txt`
at startup and downloads the signed release's `/downloads/MapWalker-VERSION-x64.msi`
from that server. A missing feed leaves multiplayer usable and skips updates.
The [publishing guide](../installer/README.md#publishing-an-independent-fork)
explains how to add the download routes and sign your own builds.

## Upgrading an existing relay for the public plaza

Add `/v1/plaza` to the existing POST path list in the live Caddyfile alongside
`/v1/create` and `/v1/join`. Preserve all existing download handlers, mounts,
environment settings and overrides. The supplied Caddyfile is for a fresh server.
Replace `relay.py` and `test_relay.py` in the relay build directory. A relay
restart disconnects active players, so schedule it between sessions.

```sh
python3 -B test_relay.py
sudo docker compose exec https caddy validate --config /etc/caddy/Caddyfile
sudo docker compose up -d --build --no-deps relay
sudo docker compose restart https
sudo docker compose ps
```

Upgrade the relay before distributing the library-enabled client. Existing
private invite rooms still work. Check that two updated clients can join
Catedral de La Laguna without codes.
Leaving from the first client should keep the second connected. On a relay
without the new route, invite-based co-op remains available.

## Other upgrade notes

For character sharing, merge the separate /v1/character handler from Caddyfile
(65588 bytes) and the relay limits from compose.yaml (384 MiB, 640 processes).
Keep the lower limits for other routes. Each player uses a second connection.
The relay reserves up to 5 MB per character within a shared 192 MiB budget.
Uploads retry when the budget is full. Restart the HTTPS service and rebuild
the relay between games. Check for the X-MapWalker-Characters header set to 1
on a create response. Upgrade all players' games to see custom characters.

For voice, merge the new POST route `/v1/talk` and 13037-byte request limit
from `Caddyfile` into the live proxy before updating Python. Keep existing
download routes. Apply the config with `docker compose restart https` and
verify the new relay advertises `X-MapWalker-Voice: 1` after upgrading.
A proxy that blocks the new route will break sync for voice clients.

For relay updates, replace `relay.py` and `Dockerfile`, retain `.env` and run
`docker compose up --build -d --no-deps relay`. Preserve the deployed Caddyfile,
Compose override and downloads directory if serving Windows installers.
Stop with `docker compose down`. Restarting
the relay ends all rooms. Keep the named volumes for Caddy's certificates.

If you already operate an HTTPS proxy, you can instead run
`python3 -B relay.py` on the VPS under a non-root service account and proxy
the POST routes listed in `Caddyfile` to `127.0.0.1:8787`. Preserve the
binary body and its Content-Length. Use Python 3.11 or newer. No game assets,
database or Python packages are needed.

## How it works

The relay keeps the newest frame for each connected seat in RAM. Each session
gets a separate random credential. Room codes allow joining, so share them
only with people you trust. Seats expire after 15 seconds without contact.
Leaving as host closes a private room. Up to 64 simultaneous rooms are allowed.
The server has no account system. Anyone who knows the endpoint can create
a room. Monitor usage and limit requests at your proxy if necessary.

The client posts the selected public lobby location to `/v1/plaza` as two
little-endian signed 32-bit integers in microdegrees, latitude then longitude.
An empty request selects Catedral de La Laguna. The relay assigns a seat in
the busiest non-full plaza at that location or opens another four-seat
instance. A plaza has no host. It disappears when its
last visitor leaves or expires. Its internal code cannot be used with
`/v1/join`. All seats have the 128-byte avatar limit. The character endpoint
works within each plaza, library party or private room. Game offers advertise a separate
party to other visitors in that instance. A pending offer consumes one room
slot. A party uses `party` as the create body and `party:` followed by the
ten-character code as the join body. Ordinary invite codes cannot join a party.

Travelling in a social lobby keeps the original ticket. The v3 avatar uses
the three idle action counters at byte offset 27 to identify a different
destination. The third value 100000000 marks travel. The first two encode
latitude and longitude in hundred-thousandths of a degree with offsets
9000002 and 18000001. The offline district uses (1, 0). Untagged lobby
frames refer to the original map. The relay requires matching destinations
as well as proximity for nearby audio. Party audio remains independent of
location. The relay and other room members can read these coordinates.

Airborne lobby planes use the v3 first-person flag to mark full orientation.
The face vector represents model yaw. The pose float stores two 12-bit
angles, with combined roll and turn bank in the upper bits and pitch in
the lower bits. Each angle uses 4096 steps per turn starting at −180°.
Clients divide the packed integer by 8388608 and subtract one. Without
the flag, the pose float still represents bank in radians. The relay
forwards these fields unchanged.

The authenticated /v1/character endpoint stores one selected MWC1 file per
seat in RAM. Room members list completed revisions and download chunks of
up to 64 KiB using the seat serial and revision. The relay and room members
can read these files. Replacing the character, leaving or expiring the seat
discards the previous file on the relay. The client validates every mesh
and animation before use. Run MapWalker --test-online path/to/Flux.mwc
against the local relay to exercise sharing, switching and rejoining.

Voice clients send the same ticket, a little-endian 16-bit game frame length,
the game frame and up to 150 ms of signed 16-bit little-endian 16 kHz mono
audio per request. Responses prefix the ordinary sync result with its 16-bit
length, then append speaker seat (one byte), byte length (two bytes) and
audio for each nearby speaker. Each recipient drains its own bounded queue.
The relay can read audio. In a plaza or private invite room it checks reported
avatar positions and round. Library party members can speak throughout the
waiting room and game, regardless of distance or whether the map has loaded.
It does not record conversations to disk. Legacy sync requests carry no audio.

The host's game runs the simulation. The relay sees client IPs, the selected
map coordinates and gameplay state. It does not distribute map files or
images. Each guest loads the same coordinates independently, so different
local caches can produce small scenery differences. A real location may take
longer to load than the offline district. There is no host migration, saved
match or anti-cheat. Treat public visitors as strangers.

## Checks

Run `python3 -B test_relay.py` to check isolation, seat reuse, room capacity,
expiry and request limits. For a local two-client test, start the relay on
the default loopback port, then run the following from a writable directory
on the Windows computer with Python 3 and the installed game.

```powershell
python -B path/to/test_clients.py "$env:LOCALAPPDATA/Programs/MapWalker/MapWalker.exe"
```

Use `MapWalker --smoke library` to capture startup, the library and solo play.
For a two-client library launch, run `MapWalker --smoke party` twice against
the local relay, setting `MAPWALKER_TEST_CODE=visitor` only for the second
process to distinguish the two characters. Start with the cathedral map cached.

This uses `http://127.0.0.1:8787`, the only plain HTTP address allowed by
the game. It checks combat and room lifecycle, then captures two hidden
game windows in `online.png`, `lobby.png`, `host.png` and `guest.png`.

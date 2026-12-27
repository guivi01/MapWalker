# MapWalker Linux relay 1.7.0

One public Linux machine can serve multiple private four-player rooms. The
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
3. Extract the server bundle on the VPS. From the directory containing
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
   request uses an invalid room code. Expect HTTP 404 with an empty body and the `X-MapWalker-Relay: 1.7.0` response header.

```sh
curl -i --data-binary '0000000000' https://play.example.org/v1/join
```

5. In MapWalker choose **Online**, enter your hostname and choose **Create
   private room**. Send **Copy invite** to your friends privately. They paste
   the entire invite into the relay field and choose **Join room**. Once
   everyone is ready, the host clicks **Start match**.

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
the five POST routes listed in `Caddyfile` to `127.0.0.1:8787`. Preserve the
binary body and its Content-Length. Use Python 3.11 or newer. No game assets,
database or Python packages are needed.

## How it works

The relay keeps the newest frame for each connected seat in RAM. Each session
gets a separate random credential. Room codes allow joining, so share them
only with people you trust. Seats expire after 15 seconds without contact.
Leaving as host closes the room. Up to 64 simultaneous rooms are allowed.
The server has no account system. Anyone who knows the endpoint can create
a room. Monitor usage and limit requests at your proxy if necessary.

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
The relay can read audio and checks the reported avatar positions and round.
It does not record conversations to disk. Legacy sync requests carry no audio.

The host's game runs the simulation. The relay sees client IPs, the selected
map coordinates and gameplay state. It does not distribute map files or
images. Each guest loads the same coordinates independently, so different
local caches can produce small scenery differences. A real location may take
longer to load than the offline district. There is no host migration, saved
match or anti-cheat. Use this for private play with friends.

## Checks

Run `python3 -B test_relay.py` to check isolation, seat reuse, room capacity,
expiry and request limits. For a local two-client test, start the relay on
the default loopback port, then run the following from a writable directory
on the Windows computer with Python 3 and the installed game.

```powershell
python -B path/to/test_clients.py "$env:LOCALAPPDATA/Programs/MapWalker/MapWalker.exe"
```

This uses `http://127.0.0.1:8787`, the only plain HTTP address allowed by
the game. It checks combat and room lifecycle, then captures two hidden
game windows in `online.png`, `lobby.png`, `host.png` and `guest.png`.

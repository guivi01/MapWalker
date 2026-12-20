# MapWalker Linux relay 1.5.0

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
   request uses an invalid room code. Expect HTTP 404 with an empty body and the `X-MapWalker-Relay: 1.5.0` response header.

```sh
curl -i --data-binary '0000000000' https://play.example.org/v1/join
```

5. In MapWalker choose **Online**, enter your hostname and choose **Create
   private room**. Send **Copy invite** to your friends privately. They paste
   the entire invite into the relay field and choose **Join room**. Once
   everyone is ready, the host clicks **Start match**.

For relay updates, replace `relay.py` and `Dockerfile`, retain `.env` and run
`docker compose up --build -d --no-deps relay`. Preserve the deployed Caddyfile,
Compose override and downloads directory if serving Windows installers.
Stop with `docker compose down`. Restarting
the relay ends all rooms. Keep the named volumes for Caddy's certificates.

If you already operate an HTTPS proxy, you can instead run
`python3 -B relay.py` on the VPS under a non-root service account and proxy
the four POST routes listed in `Caddyfile` to `127.0.0.1:8787`. Preserve the
binary body and its Content-Length. Use Python 3.11 or newer. No game assets,
database or Python packages are needed.

## How it works

The relay keeps the newest frame for each connected seat in RAM. Each session
gets a separate random credential. Room codes allow joining, so share them
only with people you trust. Seats expire after 15 seconds without contact.
Leaving as host closes the room. Up to 64 simultaneous rooms are allowed.
The server has no account system. Anyone who knows the endpoint can create
a room. Monitor usage and limit requests at your proxy if necessary.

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

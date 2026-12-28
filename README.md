# MapWalker 1.9.2

[Play online](#public-plaza) · [Architecture](#how-multiplayer-works) · [Deploy the relay](#deploy-the-linux-relay) · [Publish the MSI](#build-and-publish-the-windows-client)

MapWalker opens in a shared, zombie-free lobby at **Catedral de La Laguna**. Press **L** anywhere or click the arcade cabinet near spawn to open the game library. **Zombie Survival** is included. Play solo or invite other visitors. The lobby remains available to everyone who stays behind.

In the default overhead view, your character faces the mouse cursor while you move independently. **W** moves up the screen, **A** left, **S** down and **D** right, even when you rotate the camera. Hold **Shift** to run. In Zombie Survival, **left-click** to attack. The green dot turns red over a zombie, even outside attack range.

Press **V** during play to switch to first person. Move the mouse to turn and look up or down. **W/S** move forward and back, **A/D** strafe, and **Shift** runs. Aim with the centre crosshair and left-click to attack. You can move while firing. **F** collects supplies and **1–9** select weapons. **Esc** or **M** opens the menu and releases the mouse. Press **V** again to restore the previous overhead angle and zoom.

In overhead view, rotate with Q/E and zoom with the wheel. Press C to toggle a close-up of Flux. Use Q/E to see the outfit from different angles. The clock above the radar follows local time when live daylight data is available. Press either bracket key to switch to manual time and F9 to return to local time. The offline clock starts at 09:00. In manual or offline mode one real second advances one game minute during active play. Tap `[` to rewind 15 minutes or `]` to advance 15 minutes. Hold either key to move three game hours per second after a short delay. The accelerated clock pauses in the menu, while the game is unfocused and after victory or defeat. Changing the time affects lighting and leaves combat speed unchanged. Press M to open the menu and Escape to toggle it. Close the window to quit. Closing the game waits for pending requests. A map request can take 40 seconds, plus one lighter retry after HTTP 502 or 504.

In third person, foreground buildings automatically disappear when they block the area around your character. Zooming out widens the clear area to a maximum of six metres on each side. Slate-grey footprints mark the ground where hidden buildings still block movement. Walkable passages stay clear. Hidden buildings still block shots and cast shadows. Run `MapWalker --smoke alley` to preview the effect in a narrow gap.

## Installed Steam games on Windows

Press **L**, then **Steam games**. Search by title, scroll between pages or choose **Favourites** or **Recent**. Select a card and choose **Play on Steam**. Steam handles account access, updates and launch prompts. Refresh after installing or removing games.

MapWalker reads local Steam manifests across library folders and uses cached covers when available. Installed titles can include tools and games associated with another account. The list, covers and launch history stay on your PC. Favourites and recent launch requests are saved in `%LOCALAPPDATA%\MapWalker-steam.txt`.

**Talk while playing**

1. In a public lobby, open **Steam games** and select **Invite lobby to voice**. Anyone in the lobby can join. Other players on v1.9.0 or later press **L** and choose **Join P1 voice party** (the player number varies).
2. Each player launches their own game. Join the same match using the game's own multiplayer controls. A voice invitation never starts another player's game.
3. Hold **F10** in the Steam library or while MapWalker is minimised to talk. Release it to stop. **F8** in MapWalker opens sound settings. Mic mute still applies. Public proximity chat is disabled while playing externally. In a private social lobby, the usual 25 metre range applies.
4. MapWalker stops rendering while minimised. It restores when Steam reports the game has stopped. Use the taskbar to return manually if launch is cancelled or exit detection is unavailable. The host can choose **End voice party**.

For a local scan without launching anything, run `MapWalker.exe --check-steam`. Run `python assets/test_steam.py build/Release/MapWalker.exe` for synthetic multi-drive tests.

## Windows updates

Install 1.9.2 manually if you have a version older than 1.6.0. While the starting map loads, MapWalker checks `https://mapwalker.guivi.one/downloads/latest.txt` in the background, even with a custom multiplayer relay. If a newer release is available, MapWalker asks before joining the lobby. Choose **Download & install** to start the download or **Later** (Esc) to continue and check again on the next launch. On v1.9.0, open **L** then **Locations** to see the update prompt. You can cancel the download. After verification, the game exits and Windows Installer opens. Complete setup and reopen MapWalker. If the service is unavailable, the game still works offline.

## Public plaza

MapWalker loads your public home and joins automatically. No invite or account is required. Each four-person plaza groups players who chose the same map centre on the same relay. Full plazas get another instance. Press **Esc** during startup loading for a local district. If the relay is unavailable, the local lobby still supports the library and solo play.

**Change your public home.** Press **L**, choose **Locations**, and select a preset, search result or coordinates. Choosing Locations leaves the current plaza. You enter the selected district locally as soon as it loads. Press **L** and choose **Play solo** to start Zombie Survival there. To make it your public home, reopen **L** then **Locations** and choose **Save current map and join**. **Reset to La Laguna** restores the original home. The Windows preference is stored in `%LOCALAPPDATA%\MapWalker-plaza.txt`. Your selected map centre is sent to the relay when joining. Private lobby preferences are separate.

**Play together.** Press **L** or **M** to open the library and choose **Invite lobby to play**. Other visitors select **Join player 1**, for example, to join that player's party. The organizer chooses **Start survival** when everyone has joined. The game starts in the lobby district. Press **M** during the game to return to the public lobby. Leaving as party leader closes the match. Players rejoin the available public lobby at their saved location. They may enter different instances if one is full.

**Talk.** Hold **T** for proximity voice within 25 metres. The organizer switches to party voice when the first player joins. Party members can talk in the waiting room, library and game regardless of distance. Release and press **T** again when changing voice channels. A muted microphone stays muted. Public sessions use push-to-talk even if your private setting is open mic. Use **F8** to test devices. Your selected .mwc file is shared with everyone in your public lobby and any party you join.

Use the [updated relay](server/README.md#upgrading-an-existing-relay-for-the-public-plaza). Anyone in a plaza can hear nearby speech and join an advertised party. Use private invites for friends.

## Private social lobby

Press **L** and choose **Private rooms**, then **Create social lobby**. Opening Private rooms leaves the public lobby. Copy the private invite, send it to your friends and select **Enter lobby**. Friends paste the invite into the **Join a friend** field and select **Join room**. Use matching clients with lobby support. The existing relay supports four people per room.

The first private lobby opens at **Catedral de La Laguna**. To change your default, load a district, press **M**, open **Private rooms** and select **Use current map**. **Reset to La Laguna** restores the cathedral. The preference is stored in `%LOCALAPPDATA%\MapWalker-lobby.txt` on Windows. Joining someone else's room uses their map without changing yours. The saved preference is a location. Each new room has its own invite.

Walk around with **WASD**, switch views with **V**, and hold **T** to talk with nearby players using the default voice settings. **F8** opens sound controls. The lobby has no zombies, weapons, pickups or combat. Press **M** to reopen the room menu. The host can choose **Start zombie survival here** and later **End match and return to social lobby**. Switching resets the match and moves everyone to the spawn area in the same district. The invite stays valid until the host closes the room.

## Online co-op

Use matching MapWalker 1.9.2 clients and a running [Linux relay](server/README.md). Each player connects outbound to the relay. The host can play behind a home router without opening ports.

1. Choose a character. The host chooses a location, then presses **M** and selects **Private rooms**. The default host location is Catedral de La Laguna. Choose Offline district for a match without geographic data.
2. The host clicks **Create survival game**, then **Copy invite**. This starts a fresh team game on the current district and shares its location with the relay and guests. The default relay is `mapwalker.guivi.one`. Change **Relay server** or set `MAPWALKER_SERVER` to use another relay.
3. Friends paste the full invite into the **Join a friend** field and click **Join room**. A ten-character code alone works when both players use the same relay.
4. Once the lobby shows everyone ready, the host selects **Start match**. Up to four survivors share team HP, weapon unlocks, ammunition, supplies and zombie waves. The host controls time and can press **R** to restart after defeat or victory.

The match stays within one 500 m district. Press **M** to return to the room, copy the invite or leave. The match continues while the menu is open. The host must stay connected. Leaving returns you to a local lobby. Public visitors can form groups through the separate plaza.

## Proximity voice on Windows

Hold **T** in a social lobby or co-op match to speak. Nearby players hear full volume within
two metres. Voices get quieter as you move apart and fall silent at 25 metres.
The HUD shows your mic status. The library and party menus support push-to-talk. Sound settings and loss of game focus pause transmission.

Open **Sound** from the map or room menu, or press **F8**. Use the arrows to
choose a microphone and speakers. Speak while adjusting input gain and watch
the level meter. Lower the gain if it peaks. **Test mic** records three seconds
in memory and plays them back locally. **Test speakers** plays a short tone.
Voice volume adjusts both tests and incoming voices. Use **Refresh** after
connecting a headset. Choose muted, push-to-talk or open mic, then close with
**Done** or **Esc** to save to `%LOCALAPPDATA%/MapWalker-voice.txt`.
Use headphones with open mic to avoid echo.

Both players need voice-capable clients and a [voice relay](server/README.md).
The relay can read audio. Public lobbies and private invite rooms use proximity voice. Library parties use group voice. Use a trusted relay.

## How multiplayer works

The host's Windows game runs the match. The Ubuntu VM on Oracle Cloud runs a Python relay and Caddy in Docker Compose. The VM needs no game assets, graphics hardware or database. The one.com DNS A record for `mapwalker.guivi.one` points to the VM's public IPv4 address. Players make outbound HTTPS requests, so nobody needs to forward ports at home.

```mermaid
flowchart LR
    H[Host game] <-->|HTTPS 443| C
    G[Up to three guest games] <-->|HTTPS 443| C
    B[Installer download] -->|HTTPS GET| C
    subgraph VM[Oracle Cloud Ubuntu VM]
        C[Caddy] <-->|HTTP POST on internal port 8787| R[Python relay]
        R --- M[Rooms in memory]
        C -->|Read only| D[Versioned MSI files]
    end
    W[Windows release machine] -->|SCP over SSH| D
```

### What travels over the network

[online.cpp](online.cpp) packs player positions, aim, characters, weapons and actions into binary messages. The host also sends the map location, game clock, enemies, pickups and shared combat state. Each client loads the district locally. Different map caches can produce scenery differences. The relay can see the shared location and gameplay data, so choose a location you are comfortable sharing.

[relay.cpp](relay.cpp) runs the HTTPS requests on a worker thread. Each player aims for one sync every 50 ms. Slow responses reduce that rate. [server/relay.py](server/relay.py) keeps only the latest update per seat and returns the other seats' updates on each sync.

```mermaid
sequenceDiagram
    participant H as Host
    participant R as Relay via Caddy
    participant G as Guest
    H->>R: POST /v1/create
    R-->>H: Room code and host ticket
    H-->>G: Share hostname#code privately
    G->>R: POST /v1/join with code
    R-->>G: Guest ticket
    loop While connected
        H->>R: POST /v1/sync or /v1/talk with ticket and match state
        R-->>H: Latest guest updates
        G->>R: POST /v1/sync or /v1/talk with ticket and player actions
        R-->>G: Latest host and other player updates
    end
    H->>R: POST /v1/leave closes room
```

Each ticket includes the ten-character room code, a seat number and a private 32-byte key. Share only the invite. There are no accounts or anti-cheat checks. Anyone reaching the service can create a room, up to 64 concurrent rooms. A guest leaving frees their seat. After 15 seconds without contact a seat expires. Losing the host or restarting the relay ends the match.

## Deploy the Linux relay

The current installation uses Ubuntu 24.04 on an Oracle AMD E2 Micro VM. The following steps reproduce it on a fresh VM. For an existing installation, see [Updating the relay](#updating-the-relay).

1. Use a public subnet with a public IPv4 address and a `0.0.0.0/0` route to the internet gateway. Allow inbound TCP 80 and 443 for Caddy. Limit SSH on TCP 22 to the administrator's public IP where possible. Keep 8787 private.
2. In one.com DNS, point the `mapwalker` A record at that public IP. Check it with `nslookup mapwalker.guivi.one`. Update DNS if the VM address changes.
3. From the repository root in Windows PowerShell, set the variables below for your VM. Use the actual path to your private key. Keep the key outside the repository. Verify the SSH host fingerprint on first connection.

```powershell
$Target = 'ubuntu@mapwalker.guivi.one'
$Key = "$HOME\.ssh\mapwalker.key"
ssh -i $Key $Target 'mkdir -p ~/mapwalker'
scp -i $Key server/relay.py server/Dockerfile server/Caddyfile server/compose.yaml server/test_relay.py "$($Target):mapwalker/"
ssh -i $Key $Target
```

Run these commands in the Ubuntu session. Replace the domain if hosting your own relay.

```bash
sudo apt update
sudo apt install -y docker.io docker-compose-v2
sudo systemctl enable --now docker
cd ~/mapwalker
python3 -B test_relay.py
printf 'MAPWALKER_DOMAIN=%s\n' mapwalker.guivi.one > .env
sudo docker compose config --quiet
sudo docker compose up --build -d
sudo docker compose ps
sudo docker compose logs --tail=30 https relay
```

Caddy requests and renews the HTTPS certificate. Keep its named volumes across deployments. If certificate validation times out, check DNS, the subnet's security list and the internet gateway. Both containers can be running while public access is blocked.

From Windows, verify the public relay with an intentionally invalid room code.

```powershell
curl.exe -i --data-binary '0000000000' https://mapwalker.guivi.one/v1/join
```

Expect HTTP 404 with an empty body and the `X-MapWalker-Relay: 1.8.0` response header. For an end-to-end check, create a private room, join from a second client and start a match. See [relay checks](server/README.md#checks) for local automated tests.

### Updating the relay

Schedule relay restarts between matches. For character sharing, merge the separate
`/v1/character` proxy route (65588 bytes) and the relay memory and process limits
from [compose.yaml](server/compose.yaml) before rebuilding. See the
[relay upgrade notes](server/README.md) for capacity and verification. For the voice upgrade, first merge
`/v1/talk` and the 13037-byte request limit from [Caddyfile](server/Caddyfile)
into the live proxy and restart the HTTPS service. For a Python or Dockerfile update, use the same PowerShell variables and run from the repository root.

```powershell
scp -i $Key server/relay.py server/Dockerfile server/test_relay.py "$($Target):mapwalker/"
ssh -i $Key $Target 'cd ~/mapwalker && python3 -B test_relay.py && sudo docker compose up -d --build --no-deps relay && sudo docker compose ps'
```

Preserve `.env`, `downloads/` and `compose.override.yaml`. Merge any proxy changes into the deployed `Caddyfile` so the download route survives. Publishing a client alone requires no relay rebuild.

## Build and publish the Windows client

Follow the [Windows build prerequisites](installer/README.md#rebuild). From the repository root in PowerShell 7, use the same `$Key` and `$Target` as above. The publisher requires a trusted SSH host entry and a remote user with noninteractive sudo access to Docker.

```powershell
$Version = '1.9.2'
./installer/Build.ps1 -Version $Version
./installer/Publish.ps1 -Version $Version -Key $Key -Target $Target -CheckOnly
./installer/Publish.ps1 -Version $Version -Key $Key -Target $Target
```

1. **Build** creates `build/dist/MapWalker-1.9.2-x64.msi`. The MSI is unsigned. Set the new three-part version in `version.h` before building and keep the WiX upgrade code unchanged.
2. **CheckOnly** signs the version, byte count and SHA-256 with the Windows user key `MapWalker.UpdateSigning.v1`, verifies them with the built client and confirms the local file and remote configuration without uploading. The publisher targets the MapWalker deployment and verifies downloads on `mapwalker.guivi.one` even when SSH uses an IP address.
3. **Publish** uploads the MSI to a temporary file over SCP and checks its SHA-256 on the VM. The first run backs up the Caddyfile, adds a download route and mounts `$HOME/mapwalker/downloads` read-only in Caddy. Run the first publish between games because Caddy may briefly restart. The script stops for manual review if a Compose override already exists before setup.
4. **Verify and share** only after the script prints `Verified download`. It downloads the public MSI over HTTPS and compares its SHA-256 with the local build. Anyone with the URL can download it. Older versions remain available under their own filenames.

The URL for this version after publishing is `https://mapwalker.guivi.one/downloads/MapWalker-1.9.2-x64.msi`. After verifying the public MSI, Publish.ps1 atomically replaces the signed update manifest. Test with `build/Release/MapWalker.exe --test-update-feed` to download and verify the current release without launching Setup. A Git tag alone does not upload an installer.

## Loading a map

The animated route appears while MapWalker loads Catedral de La Laguna from the cache or downloads the map. Press **Esc** during startup to skip to the offline district. MapWalker also falls back to that district if the map fails to load. After you choose a location, the menu shows its name, elapsed time and current loading stage. The moving dot indicates activity. It can repeat while a download is pending. Press **Esc** or choose **Explore while loading** to keep playing on the current map while the new one loads. A smaller indicator stays visible until the game switches maps or reports an error.

Run `MapWalker --smoke default` to preview the default starting view. Run `MapWalker --smoke loading` in an empty directory to capture startup, loading and entry into the offline district as `startup.png`, `loading.png` and `loaded.png`.

## Live weather

Set `OPENWEATHERMAP_API_KEY` before starting MapWalker or put the key alone on the first line of `openweathermap.key` in the working directory. The environment variable takes priority. Git ignores the project root copy. Keep the key out of distributed builds. Restart after changing the key.

On geographic maps the upper-left panel shows current conditions and Celsius temperature from [OpenWeather](https://openweathermap.org/api/current). The game sends the player's map coordinates over HTTPS when play starts, then every ten real minutes or after moving two kilometres from the last lookup. Cloud cover changes the sky, direct light and shadows. Wind carries clouds, rain and snow. Reduced visibility adds distance fog. Rain darkens surfaces. Snow builds up in patches on ground and roofs, with less settling on steep slopes. Moderate snowfall at or below freezing covers level ground in about two minutes of play. Snow remains after the flakes stop and melts above 0 C, faster on roofs and in warm rain. Full ground cover melts in about three minutes at 4 C. This visual layer follows the player across streamed map sections and resets when loading a district or restarting the application. Run `MapWalker --smoke snow` in a scratch folder to capture six stages from fresh snowfall through thaw. Changing the game clock does not fetch historical weather. Without a key the game omits the weather display and makes no weather requests.

Players and upright zombies leave alternating footprints in snow. Zombies take shorter, wider steps. Tracks remain while the snow is undisturbed. Moderate snowfall fills a fresh print in about 30 seconds, even at full ground cover. Melting snow reveals the underlying ground. The game retains up to 2,048 prints per encounter and draws nearby tracks. Run `MapWalker --smoke footprints` in a scratch folder to capture fresh, partly covered and buried tracks.

From the project root, run `./build/Release/MapWalker.exe --weather 28.488871 -16.316197` to test La Laguna without opening the game. If the HUD says "Check API key", verify that the key is active and has access to Current Weather Data. Temporary connection errors show "Unavailable" and retry after two minutes.

## Custom Blender characters

Open **Character** and drag a single .mwc file onto the window. **Space** toggles walking, **left Shift** previews running while walking, and **Tab** switches between the import and the roster. Confirm with **Enter** or cancel with **Esc**. Confirming a custom character saves a local copy of the model and its animations. Moving the original export will not affect the saved copy. To update the model, import the new export and confirm again. In public lobbies, library parties and private co-op the selected .mwc is shared automatically with all room members, including late joiners. The original Blender project and filename stay local. Other players see Flux until their game has validated the character, or if their game or relay lacks character sharing. Only use models you are comfortable sharing.

Use the **CharacterKit** folder beside the executable or [follow the creator guide](assets/CharacterKit.txt). Save a copy of [Flux.blend](assets/Flux.blend), edit the meshes and animate the joints. Run [export_character.py](assets/export_character.py) in Blender to create the shareable file. Both the exporter and the game check the standing model and every animation frame. The standing height range is 1.60-2.20 m. The game uses custom cycles for forward unarmed movement in third person and its own rig for combat and other poses.

For a regression check, run these commands from the repository root with Blender on PATH.

    blender --background --disable-autoexec assets/Flux.blend --python-exit-code 1 --python assets/export_character.py -- build/Flux.mwc
    python assets/test_character.py build/Release/MapWalker.exe build/Flux.mwc

## Choose a character

Press **L** in the lobby and choose **Character** at the top of the game library. You can also open it from **Locations**. Click a portrait or use the arrow keys. Hold **Q/E** to turn the preview and press **Space** to toggle walking. Click **Select** or press **Enter** to confirm. **Esc** cancels. Resume the game or choose a location.

Flux is the default. Cinder, Vex, Quartz, Zephyr, Onyx, Ember, Sable, Drift, Summit, Helix, Glint, Slate, Prism, Flint and Volt share the same movement, combat and health rules. Switching preserves your current gear, health and progress. MapWalker restores your last confirmed selection at startup. Selecting a roster character replaces any saved custom model. The selection is stored in `%LOCALAPPDATA%\MapWalker-character.dat` on Windows and `~/MapWalker-character.dat` elsewhere. A missing or invalid save defaults to Flux.

Run `MapWalker --smoke roster` in an empty directory to capture the selector and the full-body lineup as `roster.png` and `lineup.png`.

## Search

Submitting a new text query sends it to [Photon](https://github.com/komoot/photon) at https://photon.komoot.io/api/. Successful nonempty results are saved in `maps/search/` and reused for the same query, including offline. Saved results can reveal searched addresses. Custom Photon endpoints bypass this cache. No queries are sent while typing. Set MAPWALKER_PHOTON to a trusted Photon-compatible search endpoint to change providers. Selecting a match loads the map around its coordinates. Coordinate entry bypasses Photon. The default game font has limited support for non-Latin text.

## Carrying equipment

Flux starts unarmed. Look for gold weapon labels, move within 1.5 metres and press **F** to collect and equip a weapon. Press **1** for empty hands, **2** for the baseball bat or **3** for the machete. The highlighted option shows what Flux is carrying. Press **C** for a close-up. Left-click once per swing. Weapon selection stays locked until recovery ends. In overhead view, aim also stays locked during the swing. Flux automatically swings low at a crawler in reach. Restarting or changing locations resets the selection.

Run `MapWalker --smoke bat` or `MapWalker --smoke machete` in separate empty directories to save a close-up of each item as `smoke.png`.

| Weapon | Damage | Standing reach | Crawler reach | Swing time |
| --- | ---: | ---: | ---: | ---: |
| Baseball bat | 65 | 1.73 m | 1.37 m | 0.88 s |
| Machete | 45 | 1.54 m | 1.24 m | 0.58 s |

Flux steps into a two-handed bat sweep that stuns for 0.55 seconds. The machete cuts diagonally from the shoulder and stuns for 0.31 seconds. Against crawlers, Flux bends his knees and lowers the swing. Each swing can hit one zombie at the halfway point. Run `MapWalker --preview-weapons` in an empty directory to capture both standing and low attacks at 30 fps.

## Ranged weapons

Collect a gold-labelled weapon with **F**. Use its number key to re-equip it. Aim with the cursor or first-person crosshair. Hold the left mouse button for automatic fire with the Lewis gun or M249 Minimi, or click once for a single shot. Other guns fire once per click. Each shot spends one loaded round, shell or grenade. The upper-right panel shows loaded rounds, magazine size and spare ammo. Press **R** to reload, including with rounds still loaded. You can move during a reload. Switching weapons cancels it. The shotgun inserts one shell per cycle until full or out of shells. Shells already inserted stay loaded. After victory or defeat, **R** still restarts the match.

Each player has a separate magazine for each gun. The team shares reserves in co-op. Your first pickup of a gun grants a loaded weapon and full reserves. Once collected, that weapon stops spawning for the rest of the run. Weapons, magazines and reserves carry between waves until you restart or change locations.

**Ammo crates** have an orange label and three orange bars on the radar. Press **F** within 1.5 metres to add half of each owned gun's reserve capacity, up to its limit. A crate stays available if all reserves are full or you have no guns. All players need the updated client. The existing Linux relay works unchanged.

Use `--smoke reload` in an empty directory for a 24 fps sequence of the six reload animations. Use `--smoke reload-fps` for first-person stills and `--smoke ammo` for the crate.

| Key | Weapon | Base damage | Range | Time per shot | Loaded | Reserve | Reload |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| **4** | Pistol | 45 | 30 m | 0.36 s | 12 | 24 | 1.35 s |
| **5** | Shotgun | 40–100 | 12 m | 0.87 s | 5 | 10 | 0.68 s per shell |
| **6** | BB gun | 16 | 18 m | 0.16 s | 20 | 60 | 1.55 s |
| **7** | Grenade launcher | 67–135 | 27 m | 1.35 s | 1 | 4 | 2.10 s |
| **8** | Lewis gun | 32 | 36 m | 0.15 s | 24 | 48 | 2.65 s |
| **9** | M249 Minimi | 24 | 38 m | 0.10 s | 50 | 100 | 3.25 s |

Pistol, Lewis gun, M249 and BB shots stop at the first zombie in their path. The shotgun hits a cone of zombies and deals more damage up close. Hits register when the gun fires, with short streaks showing the path of the shot. Grenades follow a gravity-driven arc toward the clicked spot and explode on arrival, about 0.4–1.13 seconds after launch depending on distance. They damage zombies within 3.4 metres, with the strongest effect at the centre. Cover blocks shots and blast damage.

Run `MapWalker --smoke firstperson` in an empty directory to check crosshair targeting and capture the M249, fists, bat and machete at eye level. Run `MapWalker --smoke guns` in an empty directory to capture the six models in `gun4.png` through `gun9.png`. Run `MapWalker --smoke minimi` to capture two bursts and recovery at 60 fps in `minimi000.png` through `minimi149.png`. Use `MapWalker --smoke projectiles` to capture a 60 fps sequence of pistol, shotgun and grenade fire in `projectile000.png` through `projectile215.png`.

## Flux's unarmed strikes

Aim at a target and left-click once per strike. Flux checks the closest object in reach in front of him. Targets up to 65 cm above his feet trigger a random left or right stomp. Taller targets and open space trigger a random left or right punch or high kick. Walk close to a stone on a pond bank in the offline district to try a stomp. Trees and building walls also count as targets. Use C for a close-up. Hold a movement key to resume moving when the strike ends. Flux keeps a fighting stance for ten seconds after the last punch or high kick, then lowers his hands. Moving temporarily blends out the stance. Stomps leave the timer unchanged. Nearby zombies in front take priority over scenery. Only zombies and Flux take damage.

Run `MapWalker --preview-guard` in an empty directory to capture the stance and timeout at 15 fps. Run `MapWalker --preview-strikes` in an empty directory for a 30 fps preview of the six moves in `strike000.png` through `strike191.png`.

## Surviving encounters

Clear ten levels on your chosen map. Each level starts with eight seconds to collect supplies. The lower left panel shows the level, zombies left, health and total kills. After the last kill, the next level starts three seconds later at your current location. Health and collected weapons carry over. Clear all 95 zombies to win. Press **R** after victory or defeat to start a new run.

Level 1 has five zombies. Each new level adds one zombie and increases movement speed by 5% of base speed. Upright zombies gain 10 HP and 2 damage per level, while crawlers gain 6 HP and 1 damage. Level 10 has 14 zombies moving at 145% of base speed.

Zombies spread out across nearby streets and open ground, typically 16 to 53 metres away. Cramped areas can bring them closer. Roamers spot you within 14 metres, patrols within 11 metres and guards near supplies within 8 metres. Zombies that have not spotted anyone gradually leave their posts or wandering routes to approach the nearest player, even if everyone stays still. On level 1 the first search starts 6 to 8.5 seconds after spawning, with another zombie starting roughly every 3.5 seconds. Later waves shorten these delays. Searching zombies walk or crawl, checking the nearest player's position every 2 to 4 seconds and looking for ways around obstacles. They can still give chase immediately when they spot you nearby. If you walk over 115 metres away they can relocate to the new area with their remaining health.

The radar rotates with the camera. Gold squares mark weapons, gold rings highlight new unlocks, orange bars mark ammo, green crosses show health packs and red dots mark zombies. A ring around a zombie means it is chasing you. The radar covers 55 metres and keeps distant enemies on its rim. Run `MapWalker --smoke patrol` for an overview of a live wave.

Hold Shift to sprint away or break contact behind a building. Red bars show nearby enemy health. A yellow bar fills as a zombie winds up. Standing zombies swipe, slam or bite. Crawlers rake with one arm or snap forward. Zombies switch moves on consecutive attempts. Move out of range or land a strike to interrupt it.

Confirmed hits spray blood in the direction of the blow. Droplets land on the terrain and clear after three seconds. A pool spreads beneath each fallen character. Zombie pools recede during the last second before the body disappears. Flux's pool stays until the encounter resets. Run `MapWalker --preview-blood` in an empty folder to capture two combat examples at 30 fps.

Flux rocks back from a frontal hit, pitches forward when hit from behind and doubles over when a crawler strikes. These reactions preserve your movement and attack timing. At zero health he falls onto his back before the defeat prompt appears. Press **R** to retry or **M** to choose a place. Run `MapWalker --preview-damage` in an empty directory to capture 165 frames at 30 fps.

Flux starts with 100 HP. On level 1, upright zombies have 80 HP and deal 15 damage. Punches deal 32 and high kicks deal 50. Level 1 crawlers have 50 HP and deal 10 damage. When unarmed, a left click automatically selects a 50-damage stomp against a nearby crawler. A hit requires a clear path and a target in reach at the moment of contact. Standing zombies recoil or stagger on impact. A killing blow knocks them backwards or drops them to their knees and then face down. Crawlers flinch or collapse in place. Fallen zombies no longer block movement or take hits. Bodies disappear after 7 to 13 seconds or when the wave ends. Defeated zombies stay out of the wave.

Press M to open the pause menu in solo play. After defeat press R to restart, or return to the lobby and choose Locations in the library. Choosing a new location resets health, kills and enemies. Run `MapWalker --check-battle` in an empty directory to capture an offline encounter.

## Health packs

Look for green crosses within 15 metres. Walk within 1.5 metres of a pack and press **F** to consume it. The prompt above the health bar shows how much HP you will regain. Flux uses the nearest reachable pack, up to 100 HP. At full health the pack stays on the ground.

| Pack | Restores |
| --- | ---: |
| Bandage roll | 10 HP |
| Field dressing | 20 HP |
| Medic pouch | 30 HP |
| First aid case | 40 HP |
| Trauma bag | 50 HP |

## Level progression

You start with fists. Collect weapons with **F** to keep them for the run. Each new weapon appears about 5 to 9 metres from the wave start, with the bat also nearby on level 1. Missed weapons return on later levels. Once you have every available weapon, an ammo crate takes the nearest spot. Other supplies can be up to 45 metres away. Tight streets can bring them closer.

| Level | New pickups | Ammo crates | Health drops | Gun damage |
| ---: | --- | ---: | --- | ---: |
| 1 | Bat and BB gun | 0 | 10 | Base |
| 2 | Pistol | 1 | 10 | +5% |
| 3 | Machete | 1 | 10 + 20 | +10% |
| 4 | Shotgun | 1 | 10 + 20 | +15% |
| 5 | � | 2 | 20 + 30 | +20% |
| 6 | Lewis gun | 2 | 20 + 30 | +25% |
| 7 | � | 2 | 30 + 40 | +30% |
| 8 | M249 Minimi | 3 | 30 + 40 | +35% |
| 9 | Grenade launcher | 3 | 40 + 50 | +40% |
| 10 | � | 3 | 30 + 40 + 50 | +45% |

Each level adds 5% of base ranged damage. The game applies the bonus after range or blast falloff and rounds to the nearest whole point. Melee damage stays constant. The host controls drops and damage for everyone in co-op.

Run `MapWalker --smoke packs` or `MapWalker --smoke level` in an empty directory to capture the supply models or level start in `smoke.png`.

## Continuous walking

Walk towards any edge to load the next 500 m section. Within 175 m of an edge, the game checks disk and prepares the neighbour in the background. Corners also trigger a diagonal request. The HUD shows your current coordinates. You can cross a loaded edge without respawning or reopening the menu. The offline district repeats without network requests.

The game keeps the current section and up to eight neighbours in memory. A single background worker fetches nearby sections, including elevation tiles where needed. A slow download can temporarily stop movement at the edge. You can still walk elsewhere. Failed requests retry after 15 seconds while you remain nearby, doubling the delay up to two minutes. Selecting another destination discards obsolete results. Cached files remain on disk until manually removed.

The grid uses a local projection anchored at the chosen latitude. For very long north/south journeys, scale accuracy gradually decreases. The existing polar and date-line restrictions still apply. Neighbouring downloads include a 20 m margin on each side to pick up features crossing the join. Shared terrain edges use matching elevations, but differences in map coverage can still affect buildings, trees and shorelines.

Run `MapWalker --smoke edge` for an offline screenshot across a section join. Run `MapWalker --check-stream 37.8024 -122.4187` to load the San Francisco preset and its eastern neighbour, compare the full shared edge and walk across and back. This test can download missing data. The local HTTP test covers retry and offline replay without contacting public providers.

## Map data

### Local scenery

While elevation loads for each real map section, MapWalker checks `maps/streets/` for saved street photos. On a miss, the game sends the section centre to [KartaView](https://kartaview.org/doc/faq) and requests up to four public, blurred images from its CDN. This can happen even for an older saved map. No account or token is required. The photo requests share a five-second timeout. Set `MAPWALKER_STREETS_OFFLINE=1` to allow cached photos only. A custom Overpass endpoint disables street sampling. The demo stays offline.

MapWalker runs [CLIP ViT-B/32](https://huggingface.co/Xenova/clip-vit-base-patch32) locally during map loading. It compares wide and tight crops from both sides of the street with descriptions of architectural features and tree shapes. The scores are cached by photo content in `maps/streets/*.clip2`. A repeat visit can skip both downloading and running the model. The game never uploads photos for analysis.

Strong matches influence nearby visible objects within 85 metres in the camera direction. Possible features include brick or stone sash windows, iron balconies, projecting bays, stucco terraces, curtain walls, and gables on low buildings with an inferred pitched roof. Tree forms include palms, pines, columnar trees and broad rounded crowns. Mapped tree types, explicit wall finishes, building footprints, heights and tagged roof shapes take priority. These are estimates of appearance. They cannot verify an individual species, architectural period or exact correspondence between a photograph and a building. Ambiguous views retain the procedural defaults and local colour sampling.

Where heading, field of view and GPS accuracy are available, it also tests wall visibility and warps suitably framed photographs onto up to eight walls per section. This assumes a level camera 1.8 m above ground. Cars, vegetation, lighting, GPS error and unknown camera tilt can affect results. When the field of view is missing, direction matching assumes 80 degrees and exact wall projection is skipped. Insufficient evidence leaves the generated scenery in place.

Press **F7** in the world for image credits. Street photographs and rectified textures are [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) from KartaView contributors under the [KartaView terms](https://kartaview.org/terms). Retain attribution and share-alike licensing when sharing adapted imagery.

Each `.kv` file stores the selected JPEGs, source credits and camera metadata for one section, or a record of no eligible coverage. Failed requests can be retried on later visits. These files reveal visited locations and have no automatic expiry. Move a file out of the folder to refresh that section. `--fetch LAT LON` reports cache status, sample and projected wall counts, and RGB values (zero means no colour estimate). `--check-facades` verifies texture orientation on the GPU.

Run `MapWalker --smoke scenery` to render a synthetic comparison street. `--fetch LAT LON` also reports how many photos were classified, how many used cached scores and how many objects received an inferred form.

### Building with local vision

Windows x64 builds fetch the SHA-256 checked ONNX Runtime 1.22.0 archive and quantized image model during CMake configuration. These files are copied next to the executable along with the label vectors and licenses. For an offline rebuild, retain `build/ort.zip` and `build/vision.onnx`. Other platforms can enable `-DMAPWALKER_VISION=ON -DORT_ROOT=/path/to/onnxruntime` with a matching native runtime. Set `-DMAPWALKER_VISION=OFF` for a build without the classifier.

The game needs no Python installation. To change the labels, update `assets/scenery_labels.py` and the matching indices in `vision.cpp`, then bump the score cache suffix. With NumPy, ONNX Runtime and tokenizers installed, run `python assets/scenery_labels.py build` with the same model repository's `tokenizer.json` and `onnx/text_model_quantized.onnx` saved as `build/tokenizer.json` and `build/text.onnx`. The script verifies both hashes and generates `assets/scenery.bin`.

### Street maps

Selecting an uncached place sends a 500 m square bounding box, and walking near edges automatically sends nearby uncached bounding boxes to the [VK Maps Overpass service](https://maps.vk.com/osm/tools/overpass/) by default. Set MAPWALKER_OVERPASS to a trusted Overpass interpreter URL to change providers. Public servers may reject requests or be unavailable. See [server policies](https://wiki.openstreetmap.org/wiki/Overpass_API#Public_Overpass_API_instances) before wider deployment. Use a dedicated provider or your own instance for production.

The game keeps successful XML responses in maps/ under the working directory. Return to the same coordinates to play offline. New maps use the .v2.xml suffix. Older .xml maps still work offline but may lack building parts. To refresh a place, move both versions for those coordinates out of maps/ before selecting it. This cache reveals which coordinates you visited.

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), available under the Open Database License. The offline district is generated locally.

## La Laguna and Santa Cruz de Tenerife

Choose **Iglesia de la Concepción** for a view from the pedestrian square, or **Catedral de La Laguna** for Plaza de los Remedios. Choose **Santa Cruz de Tenerife** to start on Plaza de España facing the Cabildo. Walk away or zoom in to leave the opening camera view. The [municipal history of the Cabildo](https://www.santacruzdetenerife.es/web/noticias-y-agenda/cronista-oficial/cronicas/detalle-cronica/bic-xxii-cabildo-insular) and [Plaza de España](https://www.santacruzdetenerife.es/web/servicios-municipales/atencion-ciudadana/omic/noticias/noticia/plaza-espana) informed the arcades, clock tower, monument and colonnades.

La Concepción has three naves, chapel roofs, a timber gallery and a square stone tower with four clock faces, an open bell stage and an octagonal lookout. The [Canary Islands education service](https://www3.gobiernodecanarias.org/medusa/ecoescuela/recursosdigitales/files/formidable/6/parroquia-de-la-concepcion-la-laguna.pdf) describes the church and its tower. The upper arcade reaches approximately 28 m in the game, with a roof and cross above it. The [tower description](https://blogdesemi.blogspot.com/2011/03/torre-de-la-concepcion.html) informed the arrangement of openings. The municipal guides to [Nava](https://turismo.aytolalaguna.es/palacio-de-nava/), [Salazar](https://turismo.aytolalaguna.es/palacio-salazar/) and [Lercaro](https://turismo.aytolalaguna.es/palacio-lercaro/) informed the historic street treatments.

Building footprints, floor counts and construction years derive from the [Dirección General del Catastro, Ministerio de Hacienda, Spain](https://www.catastro.hacienda.gob.es/INSPIRE/Buildings/38/38023-SAN%20CRISTOBAL%20DE%20LA%20LAGUNA/A.ES.SDGC.BU.38023.zip), author and owner of the INSPIRE building data for La Laguna (38023) and [Santa Cruz de Tenerife (38900)](https://www.catastro.hacienda.gob.es/INSPIRE/Buildings/38/38900-SANTA%20CRUZ%20DE%20TENERIFE/A.ES.SDGC.BU.38900.zip). MapWalker combines these records with OpenStreetMap. Where several cadastral buildings fit one large unnamed block, the game can separate the houses and courtyards. Elsewhere it retains the mapped outlines and uses the dominant floor count to fill missing levels. Building heights, roof profiles, colours, balconies, windows and street furniture are estimates. The survey covers both municipalities. Buildings with no mapped outline can appear where their survey footprints clear existing buildings, water and roads. Small outbuildings are simplified or omitted. Street maps still stream in 500 m sections as you move, and uncached sections need a network connection.

CMake copies `assets/tenerife.bin` beside the executable. To update it with Python 3.10+, pyproj and Shapely 2.1+, run `python assets/laguna_survey.py A.ES.SDGC.BU.38023.zip A.ES.SDGC.BU.38900.zip` and rebuild. Run `MapWalker --check-district` from the directory containing the nine cached `maps/*.v2.xml` sections to check the building meshes without network access.

Select **Catedral de La Laguna, Tenerife** to start in the plaza facing the cathedral. The opening view widens to include the lantern and both belfries. Walk away or zoom in to return to normal framing. MapWalker uses the OpenStreetMap outline for collision and an original exterior model based on [the municipal tourism photograph](https://turismo.aytolalaguna.es/iglesia-catedral-de-san-cristobal-de-la-laguna/). The plaza includes fan palms, paired benches, stone-edged flower beds and a paved approach. The opposite street uses the mapped building footprints with custom windows, shopfronts and the Ateneo facade. The [plaza reference](https://airial.travel/attractions/spain/la-laguna/plaza-de-los-remedios-CZCvTgNj) informed the finishes. Tower heights, furnishings and facade details are visual approximations. Run `MapWalker --check-laguna` to check the spawn and project the cathedral mesh into the opening camera without opening a window.

## Elevation and slopes

Select **San Francisco** to walk the Lombard Street switchbacks. The Windows build includes cached maps and elevation tiles for this area, its eastern neighbour and Paris. The fictional offline district stays flat.

For a real location the game checks maps/ for cached elevation tiles. Missing tiles are requested by geographic tile number from the [AWS Terrain Tiles dataset](https://registry.opendata.aws/terrain-tiles/) using the [Terrarium PNG encoding](https://github.com/tilezen/joerd/blob/master/docs/formats.md). This reveals the general location to the tile provider even if the street map was already cached. Set MAPWALKER_TERRARIUM to `offline` for cached elevation only, or set it to another trusted Terrarium base URL. A missing tile can add up to six seconds per request. If coverage is incomplete, the game identifies the flat fallback in the HUD.

Elevation is approximate. The game interpolates source pixels onto a 10 m grid with no vertical exaggeration. The terrain, player, roads and parks use the same triangle heights. Movement speed follows distance along the slope. Building floors stay horizontal and foundations extend downhill. Ponds use the average shoreline elevation with a transition around the banks. Coastal water uses sea level across map sections. The reflection pass uses one visible water level per frame. Steep slopes, retaining walls and individual steps may differ from the real street.

Elevation credits are listed in [Mapzen terrain attributions](https://github.com/tilezen/joerd/blob/master/docs/attribution.md). US terrain uses USGS 3DEP, with global GMTED2010 and SRTM courtesy of the U.S. Geological Survey. European terrain uses EU-DEM layers produced using Copernicus data and information funded by the European Union. UK terrain data � Environment Agency copyright and/or database right 2015. All rights reserved.

## Building generation

Choose **Paris** and zoom out to see the cathedral and its individual roof sections. The local Paris sample combines the original streets and outlines with a separate OpenStreetMap building-part extract. Its entrance and relation queries timed out. New downloads request both. After a gateway error the lighter query retains building parts but omits entrances and relations.

The importer in architecture.cpp reads [OpenStreetMap Simple 3D Buildings](https://wiki.openstreetmap.org/wiki/Simple_3D_Buildings). It joins multipolygon rings, cuts courtyard holes from roofs and collision geometry, and retains elevated parts. Ground parts covering at least 85% of an outline on a sample grid replace it. Incomplete or overlapping data can leave duplicate surfaces or gaps. A 2.4 m clearance allows walking beneath elevated sections.

Tagged height takes priority over estimates from floor counts and roof levels. The generator uses roof shape, height, angle, orientation and direction where supported. Flat, gabled, skillion, hipped, pyramidal, gambrel, mansard, cone and dome forms are approximations. Irregular footprints may have simplified ridges. Mapped colours tint the surface and material tags select its texture. Mapped entrance nodes position doors when they coincide with an outline vertex.

When tags are missing, MapWalker compares buildings of similar use within 120 metres in the loaded section. It uses the median of at least three floor-count estimates and a majority of at least two matching material or roof tags. Only original map data contributes to these estimates. Mapped building parts can inherit wall finishes from the parent outline.

Regional defaults cover the Paris, London, Edinburgh, Aberdeen, San Francisco, Tokyo and Tenerife areas. These are approximate geographic zones. Examples include painted siding and projecting bays, stone and sash windows, standing-seam roofs, ceramic cladding and balcony railings. Elsewhere, building use and nearby tagged examples guide the design. Colour variations are seeded by building ID. Windows, balconies and trim are procedural, and fine detail is hidden at wider zoom. The game does not download street photographs or external landmark models. The game does not yet model interiors or bridge crossings.

Run `MapWalker --fetch 48.853 2.3499` to see counts of rendered sections, tagged roof shapes, explicit heights, courtyard holes and entrance matches for a location.

## Materials and sunlight

The desktop GLSL 3.30 shaders in lighting.cpp generate stone, brick, plaster, timber, concrete, slate, terracotta, standing-seam metal and glass finishes in metres. Material selection uses mapped tags when available and architectural defaults elsewhere. These are generated textures, so the game needs no imagery downloads.

The game clock drives light direction, elevation and colour. With live data, the clock uses the location's UTC offset and the sun follows its sunrise and sunset times. Without those fields, dawn and dusk fall around 06:00 and 18:00. In co-op the host controls the clock and each client fetches weather locally. Moonlight, cool shadows and scattered warm windows keep night scenes visible. Run `MapWalker --smoke weather` in a scratch folder to capture first-person and overhead pairs for clear skies, clouds, rain, snow, fog, dusk and a rainy night (weather-0.png through weather-13.png). Run `MapWalker --smoke night` to preview the radar and lighting at 22:00. A 3072 by 3072 filtered depth map captures building shells, trees and the player. Hidden building sections continue casting shadows when the camera cuts them away. Window and trim panels receive light but do not cast individual shadows. Shadow detail decreases as the camera zooms out. If shader or depth target initialisation fails, the game logs a warning and uses a screen tint for nightfall.

## Landscape

New map requests include [OpenStreetMap coastline ways](https://wiki.openstreetmap.org/wiki/Tag:natural%3Dcoastline). The game fills the seaward side of each shoreline and stops walking at the water. Older caches outside Santa Cruz and sections without coastline geometry may still lack the sea.

The Santa Cruz harbour uses the bundled `assets/santa-cruz-coast.osm` extract, including when playing with older cached streets. CMake copies it beside the executable. Source © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), distributed under the [Open Database License](https://opendatacommons.org/licenses/odbl/1-0/). The Overpass query was `[out:xml][timeout:20];way[natural=coastline](28.450,-16.265,28.488,-16.215);out geom;`. Run `MapWalker --smoke harbour` with the Santa Cruz and eastern harbour sections available to check the quay collision and capture `harbour.png` and `harbour-overhead.png`.

Choose **Offline district** and walk northeast from the starting crossroads to find a garden pond. Ground shading distinguishes paving stones, gravel paths, asphalt, grass and soil. Recognised OpenStreetMap road surface tags override the road defaults.

Full downloads request individual trees, woodlands and grass areas. Older caches and lighter retries may lack this information. Mapped tree positions, heights and needle-leaf tags take priority. The game fills sparsely mapped green areas with repeatable tree placements that avoid roads, buildings and water. Mapped and generated trunks block movement. The player can walk under the canopy. A short stump marks the collision point when leaves would obscure the player.

Visible water uses a half-resolution mirrored view of nearby geometry, animated ripples and sun highlights. Rocks and grass decorate park shorelines. Water boundaries still use the map polygons for collision. Large rivers and lakes represented only by multipolygon relations are not imported yet.

Run `MapWalker --smoke pond` for a hidden offline garden screenshot or `MapWalker --check-water` for a GPU reflection and animation check.

## Build and check

Install raylib 6, libcurl, libpng, libjpeg-turbo 3 (TurboJPEG), Boost.PropertyTree headers and pugixml. Use CMake 3.20+ and a C++17 compiler. On this Windows machine the Release build uses these PowerShell commands from the project root.

```powershell
cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=E:/Development/Libraries/vcpkg/scripts/buildsystems/vcpkg.cmake -DCMAKE_PREFIX_PATH=E:/Development/Libraries/raylib-6.0_win64_msvc16
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
python test_download.py build/Release/MapWalker.exe
.\build\Release\MapWalker.exe
```

On other desktops with the CMake packages installed use `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and `cmake --build build`. Only Windows x64 has been tested. Python is optional and runs the local HTTP and cache test. Use `--smoke` for a hidden graphics check that writes smoke.png, or `--fetch 51.5115 -0.128` to fetch or read a cached location without opening a window.



Run `MapWalker --benchmark` in an empty directory to measure uncapped frame times in the offline street, pond and overview scenes. Each view warms up for six frames and measures 36 frames at 1280 by 800, then saves a screenshot. The reported render and shadow times measure CPU submission, including any driver waits. They are not GPU timer queries. The benchmark excludes live encounters and network downloads. Normal play retains the 60 FPS limit.

Run `MapWalker --check-layers` with a graphics context available to check road and footpath pixels across 24 camera positions, angles and zoom settings. For visual inspection, `MapWalker --smoke 48.853 2.3499 0.58 115` captures Paris with yaw in radians and an orthographic view height in metres.

Run `MapWalker --check-lighting` to verify opposing sunlight directions, shadow contrast and a textured stone wall on the GPU. An optional final argument to `--smoke` sets the sun angle in radians. For example, `MapWalker --smoke 48.853 2.3499 -1.05 180 -2.15` shows a wide view of the cathedral.

## Editing Flux

Flux walks at 1.8 m/s and runs at 5.6 m/s with Shift held. Flux shortens his stride when moving sideways or backwards and shifts his weight before strikes. The game adjusts foot placement to the local slope and drives four spring sections per coat tail from the stride and turn rate. For a repeatable visual check, run `MapWalker --preview-gait` in an empty output directory. It writes 165 frames named `gait000.png` through `gait164.png` at 30 frames per second, including a turn and stop.

Open `assets/Flux.blend` and press Space to preview the basic joint rig. Edit the meshes and viewport material colours, keeping each mesh parented to its original joint. Apply modifiers before exporting. The game drives its own walk and run cycles in `character.cpp`.

Save the scene and run these commands from the project directory with Blender on PATH.

```sh
blender --background assets/Flux.blend --python-exit-code 1 --python assets/export_flux.py
cmake --build build --config Release
```

The game embeds the generated mesh. Players don't need Blender. Run `MapWalker --smoke flux` for an offline preview in `smoke.png`. The separate generator `assets/flux.py` recreates the original scene and overwrites both the Blender file and the mesh.

## Zombie library

Open `ZombieGallery.cmd` beside the Windows executable or run `MapWalker --zombies`. Press **P** to toggle between all eight characters and a close-up of the three officers. Use **1**, **2** and **3** for Walk, Run and Crawl. Preview standing attacks with **4** Swipe, **5** Slam and **6** Bite. Use **7** Rake and **8** Snap for crawling attacks. Press **Tab** to switch to reactions. Use **1** Recoil, **2** Stagger and **3** Flinch for hits, or **4** Fall, **5** Buckle and **6** Collapse for deaths. Select **7** Idle for standing guards or **8** Rest for stationary crawlers. Hold **Q/E** to rotate, **Space** to pause and **Esc** to leave. The gallery runs separately from the live map.

| Character | Walk | Run | Crawl |
| --- | --- | --- | --- |
| Shiver | Limp with a dragging left foot | Uneven charge | Short left pull |
| Haze | Hunched, restless steps | Quick alternating reaches | High, fast scramble |
| Chime | Stiff shuffle with arms extended | Short, rigid strides | Low two-handed pull |
| Shroud | Lurching stride | Lunging sprint | Long alternating reaches |
| Murk | Heavy shoulder sway | Stomping charge | Wide, swaying crawl |
| Municipal Patrol | Left arm reaching | Quick uneven pursuit | Asymmetric hand pulls |
| Metropolitan Response | Bent-arm stride | Forward-leaning rush | Short, braced pulls |
| Rural Guard | Uneven arm swing | Heavy pursuit | Long alternating pulls |

Each level shuffles the eight character types. Any officer can appear from level one, and a full set appears once the wave has at least eight zombies. The three officers keep the same five attack slots, with different poses and timing around the shared contact frame. Municipal Patrol uses a backhand, diagonal hammer blow, collar grab, sideways rake and side snap. Metropolitan Response uses an elbow hook, two-arm shove, clinch bite, straight rake and forward snap. Rural Guard uses a rising swipe, two-fist chop, twisting bite, upward rake and twisting snap.

Each file in `assets/zombies` pairs an editable Blender rig with a GLB containing three movement loops, two idle loops, five attacks, three hit reactions and three deaths. Each attack lasts one second, with contact at frame 14 of 30. Open a Blender file, select the armature and choose an action in the Dope Sheet's Action Editor. The timeline starts at zero and defaults to the Walk length. Set the end frame to the last key of the selected action to preview the whole loop. Export all actions with vertex colours at 30 fps. Running `blender --background --factory-startup --python-exit-code 1 --python assets/zombies.py` regenerates and overwrites all eight pairs. Append `-- MunicipalPatrol MetropolitanResponse RuralGuard` to rebuild only the officers. Rebuild to copy the GLBs beside the executable.

The game uses one `Zombie` per independently posed instance with an active graphics context. Call `load` once with the kind and a compatible shader, `pose` with the motion and elapsed seconds, and `draw` with a position and heading in degrees. The caller controls translation. Keep the shader alive until the instances are destroyed.

Run `python assets/test_zombies.py` to verify all 128 exported clips and compare officer attacks. Run `MapWalker --check-officers` for close-ups of the three new rigs. With a graphics context, `MapWalker --check-zombies` renders one PNG per mode. `MapWalker --preview-zombies` writes 768 numbered PNGs at 24 fps. Use `MapWalker --preview-reactions` for just the 288 hit and death frames. Run these commands in an empty output directory.

# MapWalker development guide

These instructions apply to the whole repository. The player-facing Blender instructions live in [assets/AGENT.md](assets/AGENT.md) and ship with the Creator Kit. Keep this development guide out of that kit.

## Preserve existing behavior

**Keep MapWalker functionally unchanged unless the user explicitly requests a behavior change.** Apply that request only to the named feature and the interactions needed to make it work. Treat a bug fix as permission to restore the affected behavior. Preserve unrelated controls, defaults, visuals, saved data, multiplayer compatibility and workflows.

Before editing, trace the relevant entry point, state changes and return path. Check which other modes use the same code. If the request leaves a consequential choice unresolved, preserve the current behavior or ask a focused question. Avoid unrelated refactors, dependency changes and file moves. Keep existing work in the checkout intact.

## Architecture and responsibilities

These are logical boundaries in the current C++17 and raylib application. [main.cpp](main.cpp) coordinates several of them. Use the boundaries to scope edits without splitting the application into new modules.

### 1. Default walking and the world

- Local exploration works without a relay or an external game launcher. Preserve location search, map selection, loading progress, cancellation, retry, cached maps and the offline district.
- [world.cpp](world.cpp), [terrain.cpp](terrain.cpp) and [streaming.cpp](streaming.cpp) handle map data, elevation and continuous movement across 500 m sections. [navigation.cpp](navigation.cpp), [lighting.cpp](lighting.cpp) and [weather.cpp](weather.cpp) support the shared world. Preserve both camera views, collision, live weather and accumulated snow.
- Walking is shared by exploration, social rooms and survival. On a section crossing, keep the player, other players, encounter objects and terrain aligned. Check the calls to `Online::crossSection` and `Encounter::rebase` before changing coordinates.

### 2. Social lobby and multiplayer

- `online.lobby` selects non-combat play, including local walking. It does not imply a network connection. Check `busy()`, `connected()`, `ready` and `running` for their distinct purposes. In particular, a running lobby is still a social space.
- Preserve automatic public plaza entry at the saved home, local fallback, separate private room settings, invitations, join and leave behavior, voice and character sharing. Public plazas are hostless. Private rooms have a host who can switch between social play and survival on the same invite.
- [online.cpp](online.cpp) manages session state, party proposals and gameplay snapshots. [relay.cpp](relay.cpp) connects to [server/relay.py](server/relay.py). [voice.cpp](voice.cpp) handles audio. Keep proximity voice, party voice and mute controls distinct. Check client and server together before changing any message format.

### 3. MapWalker library

- Players open the library with **L** or the arcade cabinet. [game_library.h](game_library.h) handles cabinet placement and artwork. The room and library controls in `main.cpp` route player choices.
- Keep browsing separate from starting a game. Preserve access to Zombie Survival, solo play, invitations, private rooms, locations, character selection, sound and PC games. Joining a voice party must never launch a game for another player.

### 4. External game integrations

- Steam and Battle.net are launcher integrations compiled into [steam_library.cpp](steam_library.cpp). There is no general runtime plugin loader. [steam_menu.h](steam_menu.h) provides the shared PC games browser, filters, favourites, recent launches and background session.
- Keep discovery local. Preserve existing game IDs and saved history across providers. An unavailable launcher must leave other providers and built-in play usable. Launch only the selected game through its launcher using validated identifiers. Leave ownership, sign-in, patching and matchmaking to the external software.
- Preserve minimization, background party chat, F10 push-to-talk, mute and manual taskbar return. Steam can restore MapWalker after a confirmed running-to-stopped transition. Battle.net uses manual return. Some shared party fields still use the name `steamParty`.

### 5. Menus and GUI

- [menu_ui.h](menu_ui.h) supplies common drawing and input controls. `main.cpp` handles screen routing, [survivor_picker.h](survivor_picker.h) handles character preview and [steam_menu.h](steam_menu.h) handles PC games.
- Keep menu visibility separate from session state. Opening a menu can pause solo play while an online match continues. Preserve keyboard and mouse navigation, Back and Escape behavior, focus, readable layouts at 800 × 600 and larger sizes, and the startup update check.

### 6. 3D models, animations and character loading

- [character.cpp](character.cpp) handles the player model, poses and custom character validation. [creator_kit.cpp](creator_kit.cpp) handles the kit and Windows file dialogs. Preview changes stay separate from the saved player until confirmation. Preserve file selection, drag-and-drop, persistence and multiplayer sharing, including late joins.
- Blender is an authoring tool. Players import validated `.mwc` exports. Keep [assets/export_character.py](assets/export_character.py), the game decoder, [assets/CharacterKit.txt](assets/CharacterKit.txt) and the player guide consistent. Validate local and remote models, every animation frame, joint coverage, geometry and size limits. Appearance must not change gameplay reach, speed or collision.
- Keep the four kit files in both [CMakeLists.txt](CMakeLists.txt) and [installer/Build.ps1](installer/Build.ps1). Preserve existing player projects when saving another kit. Zombie GLB meshes and animations load separately through [zombies.cpp](zombies.cpp).

### 7. Zombie Survival

- [encounter.cpp](encounter.cpp) owns combat, waves, enemy behavior, weapons, ammunition, shared supplies, health and progression. Keep survival opt-in. Social walking must remain free of zombies, pickups and combat.
- Solo play simulates locally. In co-op the host runs the encounter and guests receive shared state. Preserve terrain loading around separated teammates, synchronized shots and pickups, late joins, round resets and return to the appropriate lobby. Keep survival rules out of general movement and menu code.

## Verify the affected boundaries

Use [README.md](README.md) and [server/README.md](server/README.md) for setup. For code changes, build and run the relevant checks. On a configured Windows checkout start with

```powershell
cmake --build build --config Release --target MapWalker
ctest --test-dir build -C Release --output-on-failure
```

| Area changed | Additional checks |
| --- | --- |
| Walking and world | Run `python test_download.py build/Release/MapWalker.exe`. Check a section crossing in both directions and both camera views. |
| Lobby, voice or co-op | Use a local relay and `--test-online` with a valid character. Check joining, leaving, voice and returning from survival. |
| Library and launchers | Run `--check-games` and `python assets/test_steam.py build/Release/MapWalker.exe`. Distinguish discovery checks from actually launching a game. |
| GUI | Inspect `--smoke menus-small` and the relevant preview, such as `--smoke library` or `--smoke creator`. Use a scratch folder for screenshots. |
| Characters | Export a copied template, run `--check-character` with the resulting file, then check preview, cancel, confirm and relaunch. |
| Survival | Check solo and co-op, combat across a section edge, shared pickups and return to non-combat walking. |

Report what changed, what was verified and any remaining gaps. Keep version changes, commits, tags, publication and live-server operations scoped to explicit user requests.

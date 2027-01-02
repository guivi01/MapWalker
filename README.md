# MapWalker 1.9.27

**English** · [Español](README.es.md)

**[Download MapWalker for Windows x64 (.msi)](https://github.com/guivi01/MapWalker/releases/download/v1.9.27/MapWalker-1.9.27-x64.msi)** | [Release notes](https://github.com/guivi01/MapWalker/releases/tag/v1.9.27)

MapWalker lets you walk or drive through real places, meet friends, talk while playing other PC games, and start a game of Zombie Survival. You can change it with an AI assistant even if you've never written a program. **Start with one small change on your own PC.** You can do that without a website, a cloud account, an API key or a public server.

| I want to… | Start here |
| --- | --- |
| Play a copy I already have | [First walk](#first-walk) · [Controls](#playing-mapwalker) · [Vehicles](#lobby-vehicles) · [Steam and Battle.net](#installed-steam-and-battlenet-games-on-windows) |
| Make a character | [Creator Kit and Blender](#custom-blender-characters). You can skip all the programming tools. |
| Change the game with my favourite AI | [Get a working copy](#get-a-working-copy) → [Brief your AI](#brief-your-ai) → [Build and check](#build-and-check) → [First change](#make-your-first-change) |
| Fix something that went wrong | [Troubleshooting](#troubleshooting) · [Save or undo a change](#save-or-undo-a-change) |
| Work on multiplayer | [Test on one PC](#test-multiplayer-on-one-pc) · [How it works](#how-multiplayer-works) · [Run a public server](#deploy-the-linux-relay) |
| Share my own version | [Licence](#licence) · [Fork and release checklist](#fork-and-release-checklist) · [Windows publishing](#build-and-publish-the-windows-client) |
| Understand the existing game | [Project map](#project-map) · [Maps](#loading-a-map) · [Weather](#live-weather) · [Survival](#surviving-encounters) · [Graphics and data credits](#map-data) |

## First walk

If you have a trusted MapWalker Windows installer (a file ending in `.msi`), open it, follow Setup and launch **MapWalker** from Start. A download of the source code contains the editable project. To turn it into a playable program, [start below](#get-a-working-copy).

On a normal launch MapWalker checks for updates, loads your saved home and tries to join a public plaza. **The microphone defaults to open.** Mute your headset before joining if you prefer, then press **F8** and select **Muted** or **Hold T to talk**. Nearby players can hear you, and the relay receives your map coordinates and any shared character. Use a public landmark when testing.

- **W A S D** move, **Shift** runs and **V** switches camera. Press **L** for the library, **Locations** to travel or **MWGames → Zombie Survival → Play solo** for survival. **Esc** backs out of menus. Close the window to quit.
- Press **Esc** while the starting map loads to explore the offline district. This skips the map load. It does not disable every network request. For a controlled first test, use the [local preview](#run-a-local-preview).
- To join friends on a different server, use **L → Server → Save & join**. [Read how this affects updates](#windows-updates) before switching.

## Get a working copy

**Already have the project folder?** Open the folder containing `CMakeLists.txt`, `main.cpp`, `assets` and `server`. This is the **project root**, the starting point for commands in this guide. Keep any unfinished work. Check `git status --short` with your assistant before changing files.

**Starting from GitHub?** A repository is the project and its change history. A fork is your own copy on GitHub. A clone is a working copy on your computer.

1. Open the project page you received. To publish your own changes later, use **Fork** and open your fork. For local experiments you can clone the original.
2. Install [Git for Windows](https://git-scm.com/downloads/win). On your chosen repository page use **Code → HTTPS** and copy the address. In File Explorer open a folder where you keep projects, right-click in the folder and select **Open in Terminal**. Use PowerShell, the Windows app for typing commands. Run these lines one at a time.

```powershell
$repo = Read-Host 'Paste the HTTPS address from Code and press Enter'
git clone $repo MapWalker
Set-Location MapWalker
Get-ChildItem -Name
git status --short
```

3. Look for `CMakeLists.txt`, `AGENTS.md`, `distribution.h`, `vehicle.cpp`, `creator_kit.cpp` and `assets/AGENT.md`. If files are missing, check the selected branch and whether the author has shared their latest work. An empty `git status --short` is normal after cloning.
4. Open this same folder in your editor or AI coding app. When you reopen PowerShell later, open it in this folder. `Get-Location` shows where you are. A ZIP download also works after **Extract All**, but has no Git history. Keep an untouched copy, or switch to a clone before following the Git steps.

## Brief your AI

Use any provider that can read text and help with C++ and Python. No AI account or API key is required by the game for development. The optional scenery model runs on the PC. Your coding assistant is a separate tool.

- **An assistant with folder access** can inspect files, edit them and sometimes run commands. Open only this project and ask it to explain proposed changes before applying them.
- **A chat-only assistant** needs context from you. Start with [AGENTS.md](AGENTS.md), the relevant section of this guide and the source files in the [project map](#project-map). Ask for one edit at a time with an exact file name, text to find and replacement. Save the file, run the check yourself and paste back the first error. A hosted Linux workspace cannot confirm what the Windows game looks or sounds like on your PC.
- **Keep private data local.** Share only the files needed. Exclude `.env`, `*.key`, `installer/secrets.*`, credentials, room invites, private chat history, `maps/`, `build/` and personal character files. Review screenshots and logs for addresses, usernames and locations. A Git ignore rule does not prevent an assistant from reading a file.

Copy this into a new conversation and replace the words in brackets.

> I'm new to programming. Help me change MapWalker on Windows. My goal is [what the player should see or do]. I will know it works when [two observable results]. Keep [existing behaviour] working.
>
> Read README.md and the root AGENTS.md. If you cannot access them, ask me for the relevant text. Check the current folder, Git status and installed tools first. Explain the existing behaviour and which files control it. Give me a short plan in plain English. Preserve my other edits. Start with a working baseline and make the smallest change that meets the goal.
>
> Tell me which window to use for each command, what it does and what success looks like. Build the game and run the relevant checks if you can. Distinguish tests you ran from checks I still need to do. Do not upload files, spend money, change a live server, commit, push, tag or publish unless I explicitly ask. Finish with a summary I can give another assistant.

## Build and check

A **build** converts the editable C++ files into `MapWalker.exe`. **CMake** organises that work, the **compiler** translates the code, and **vcpkg** installs libraries the game needs. This walkthrough targets **64-bit Windows on Intel or AMD**. Keep these tools installed for future builds. Blender, Docker and installer tools can wait.

### Install the tools once

1. Install [Visual Studio](https://visualstudio.microsoft.com/downloads/) or its Build Tools. In Visual Studio Installer choose **Desktop development with C++**, with MSVC x64/x86 tools, a Windows SDK and C++ CMake tools. Visual Studio Code alone is an editor. This project uses C++17 and CMake 3.20 or newer.
2. Install [PowerShell 7](https://learn.microsoft.com/powershell/scripting/install/installing-powershell-on-windows), [CMake](https://cmake.org/download/) if needed, and [Python 3](https://www.python.org/downloads/windows/) for tests and the local relay. Choose the installers' PATH options when offered so a terminal can find the programs. Open a **new** PowerShell window in the project root.
3. Run these checks. Expect a version for each program. If `py -3 --version` works instead of `python --version`, substitute `py -3` for `python` in the Windows commands.

```powershell
git --version
cmake --version
ctest --version
python --version
Test-Path .\CMakeLists.txt
```

The last line should say `True`. Run the following setup in the same window. **Stop at the first error.** The first installation needs internet access and may take a while. The examples use a folder named `mw-deps` in your Windows home folder, outside the repository.

```powershell
$deps = "$HOME/mw-deps"
New-Item -ItemType Directory -Force -Path $deps
git clone https://github.com/microsoft/vcpkg.git "$deps/vcpkg"
& "$deps/vcpkg/bootstrap-vcpkg.bat"
& "$deps/vcpkg/vcpkg.exe" install curl:x64-windows libpng:x64-windows libjpeg-turbo:x64-windows boost-property-tree:x64-windows pugixml:x64-windows
```

If you already have [vcpkg](https://learn.microsoft.com/en-us/vcpkg/get_started/get-started-msbuild), reuse it by adjusting the vcpkg paths. Use the dynamic `x64-windows` packages. The game needs libjpeg-turbo 3 with TurboJPEG. Keep the vcpkg folder in place after installation.

Download **raylib-6.0_win64_msvc16.zip** from the [raylib 6.0 release assets](https://github.com/raysan5/raylib/releases/tag/6.0). Extract it into `mw-deps`. These three checks should all say `True`. If you have two nested raylib folders, use the folder directly containing `include` and `lib` for `$ray` in both blocks below.

```powershell
$ray = "$deps/raylib-6.0_win64_msvc16"
Test-Path "$deps/vcpkg/scripts/buildsystems/vcpkg.cmake"
Test-Path "$ray/include/raylib.h"
Test-Path "$ray/lib/raylib.lib"
```

### Build the first playable copy

For a **fresh project** start with local image classification switched off. This avoids downloading the extra model during setup. The game keeps its mapped and generated scenery. If this folder already has a configured `build` directory, [use the existing configuration](#rebuild-after-an-edit) unless you intend to change it.

```powershell
$deps = "$HOME/mw-deps"
$ray = "$deps/raylib-6.0_win64_msvc16"
cmake -S . -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$deps/vcpkg/scripts/buildsystems/vcpkg.cmake" "-DCMAKE_PREFIX_PATH=$ray" -DVCPKG_TARGET_TRIPLET=x64-windows -DMAPWALKER_VISION=OFF
```

Look for `Build files have been written to`. This step prepares the build. Run the next block to create and test the program.

### Rebuild after an edit

Close the development game first. Run this block from the root after each C++ change.

```powershell
cmake --build build --config Release --target MapWalker
ctest --test-dir build -C Release --output-on-failure
Test-Path .\build\Release\MapWalker.exe
```

Expect `100% tests passed` and `True`. A failed build can leave yesterday's executable in place. Only test the new behaviour after a successful build. Keep the executable beside its DLLs, models and Creator Kit.

### Run a local preview

A **smoke test** opens a short automated preview and saves pictures. Run it in a spare folder so it won't overwrite your images. This menu preview needs working graphics and skips the normal public lobby and update check.

```powershell
$game = (Resolve-Path .\build\Release\MapWalker.exe).Path
New-Item -ItemType Directory -Force -Path .\build\preview
Push-Location .\build\preview
try { & $game --smoke menus-small } finally { Pop-Location }
Get-ChildItem .\build\preview\*.png
```

Open `build/preview/library.png` and `server.png`. The smallest menu should be readable at 800 × 600. To play the development build, run `.\build\Release\MapWalker.exe` from the root. The Start menu shortcut launches the installed copy. Choose **Later** if an update is offered while testing. To keep multiplayer and update checks on your PC, [start a local relay](#test-multiplayer-on-one-pc) first. Real map, weather and imagery requests are separate.

For the full Windows scenery build and MSI packaging, run `cmake -S . -B build -DMAPWALKER_VISION=ON` after configuring once, then rebuild and retest. See [local vision](#building-with-local-vision) for downloads and offline options. Other desktops with the dependencies installed can try `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and `cmake --build build`. The tested path here is Windows x64.

## Make your first change

Try a change you can see in one screenshot. Start on a clean clone and run `git switch -c clearer-server-button` to create a **branch**, a named line of work you can compare with the original. If you already have changes, ask the assistant to identify them first. Creating a branch carries those edits along.

> In the library, change the button text “Server” to “Game server”. Leave the button's position, click behaviour, saved address, networking and other labels unchanged. Find the button in RoomMenu in main.cpp. Show me the proposed difference. After applying it, rebuild, run CTest and capture the menus-small preview. Check at 800 × 600 that the new text fits and the adjacent buttons are readable. Tell me how to undo just this edit.

1. Compare `library.png` before and after. Keep a copy of the first picture under another name. The new label should fit in the same button.
2. Launch the built game. Press **L**, open the renamed button, then **Esc**. Confirm you return to the library and your server hasn't changed. A still picture alone can't check a click.
3. Run `git diff -- main.cpp`. Expect one label to change. Ask about any other difference before keeping it. This is an exercise, so you can change the text back and rebuild.

For a bug, give your assistant a report it can use to repeat the problem.

> I ran [installed or build/Release copy, version] on [Windows version]. Starting in [offline, public, private or survival], I pressed [exact steps]. I expected [result] but saw [result]. It happened [how often] in [camera view]. Here is the first error or a cropped screenshot. Reproduce it locally, explain the cause and add a check for it. Keep the other modes working.

## Project map

[AGENTS.md](AGENTS.md) describes how to preserve the game while editing it. [assets/AGENT.md](assets/AGENT.md) is a different file for Blender creators. Give an assistant the guide that matches your goal. A `.cpp` file usually contains the working code, a `.h` file describes shared parts and sometimes contains code too. `main.cpp` connects the different parts.

| What you want to change | Where to look first | Check afterwards |
| --- | --- | --- |
| Menus, keyboard shortcuts, saved choices | [main.cpp](main.cpp), [menu_ui.h](menu_ui.h), [survivor_picker.h](survivor_picker.h) | Small screen, mouse, keyboard, Back, Esc and relaunch |
| Travel, map loading, slopes, buildings | [world.cpp](world.cpp), [streaming.cpp](streaming.cpp), [terrain.cpp](terrain.cpp), [architecture.cpp](architecture.cpp) | `python test_download.py build/Release/MapWalker.exe`, cross a section boundary both ways in both views |
| Weather, snow, lighting, scenery | [weather.cpp](weather.cpp), [lighting.cpp](lighting.cpp), [vision.cpp](vision.cpp), [facades.cpp](facades.cpp) | `--smoke snow`, `--check-lighting` and [graphics checks](#graphics-and-performance-checks) |
| Driving, bikes and player movement | [vehicle.cpp](vehicle.cpp), [character.cpp](character.cpp), [main.cpp](main.cpp) | `--smoke vehicles`, enter and leave each vehicle, check another player's view |
| Blender character import and sharing | [creator_kit.cpp](creator_kit.cpp), [export_character.py](assets/export_character.py), [character.cpp](character.cpp) | [Export and import](#custom-blender-characters), cancel, confirm, restart, test a late join |
| Lobby, voice and parties | [online.cpp](online.cpp), [voice.cpp](voice.cpp), [relay.cpp](relay.cpp), [relay.py](server/relay.py) | [Local multiplayer](#test-multiplayer-on-one-pc), mute, travel and return from survival |
| Library, Steam and Battle.net | [game_library.h](game_library.h), [steam_library.cpp](steam_library.cpp), [steam_menu.h](steam_menu.h) | `--check-games` and `python assets/test_steam.py build/Release/MapWalker.exe`. Test launching separately with a game you own. |
| Survival, enemies and equipment | [encounter.cpp](encounter.cpp), [zombies.cpp](zombies.cpp), [online.cpp](online.cpp) | Solo and co-op, shared pickups, waves and return to a peaceful lobby |
| Build, server defaults and updates | [CMakeLists.txt](CMakeLists.txt), [distribution.h](distribution.h), [update.cpp](update.cpp), [installer](installer/README.md) | Rebuild, check [the signed feed](#fork-and-release-checklist) and test a clean install separately |

An option beginning with `--` goes after the program name, for example `.\build\Release\MapWalker.exe --check-games`. Use the preview folder for commands that create images. The map download test deliberately simulates some 404, 503 and 504 responses. Check `$LASTEXITCODE` immediately afterwards. Zero means success.

## Test multiplayer on one PC

The **client** is the game on each computer. The **relay** is a small program that passes messages between them. The host player's game runs survival. The relay has no graphics or map collection. You can test it with two PowerShell windows in the project root using Python 3.12 and the standard library.

**Window 1** checks the relay, then starts it. Expect `OK` from the tests and a listening message. Leave this window running.

```powershell
python -B server/test_relay.py
python -B server/relay.py
```

**Window 2** checks the client. The address `127.0.0.1` means this computer only. The number `8787` identifies the listening program. This is the only address where MapWalker accepts plain HTTP.

```powershell
.\build\Release\MapWalker.exe --test-online
$LASTEXITCODE
```

Look for the checks marked `passed` and a final `0`. To include a custom model, first [export a test character](#custom-blender-characters), then run `.\build\Release\MapWalker.exe --test-online build/Flux.mwc`. To exercise two game windows, use [test_clients.py](server/test_clients.py) from a scratch directory with the absolute path to the executable. Automatic checks do not confirm that your physical headset works.

For a manual session, run the following in **Window 2**. This environment variable is a temporary setting inherited by programs launched from that terminal. It overrides the saved server for multiplayer and updates. The Python relay alone has no download feed. The game can still request real-world data.

```powershell
$env:MAPWALKER_SERVER = 'http://127.0.0.1:8787'
.\build\Release\MapWalker.exe
```

To join twice, repeat those two lines in a third window. Use headphones or mute one client. Have one create a private room, copy its invite and join from the other. Check both players can move, see each other, leave and rejoin. Close the game windows and their test terminals to discard the override. Press **Ctrl+C** in Window 1 to stop the relay. A friend on a different PC needs a reachable HTTPS server. Never give them the loopback address.

## Save or undo a change

Git records **commits**, named snapshots on your computer. A **push** sends commits to a remote repository. A **tag** names a particular commit. Publishing a playable installer or restarting a server is a separate action.

For the single-file exercise, inspect the changes and select the file only if all its edits belong to this task.

```powershell
git status --short
git diff
git diff --check
git add -- main.cpp
git diff --cached
```

Before your first commit, check `git var GIT_AUTHOR_IDENT` and `git var GIT_COMMITTER_IDENT` privately. The name and email in commits and annotated tags travel with the repository. Each clone has its own settings. To keep your personal address private, copy your [GitHub no-reply address](https://docs.github.com/en/account-and-profile/how-tos/email-preferences/setting-your-commit-email-address) from your email settings. In the project folder run `git config --local user.name "Your chosen name"` and `git config --local user.email "YOUR_NOREPLY_ADDRESS"`, replacing both examples. Check the identities again. Changing these settings only affects future work.

Read the staged difference. If it looks right, `git commit -m "Clarify the game server button"` saves it locally.

- **Before committing**, `git restore --staged -- main.cpp` removes the file from the proposed snapshot and keeps your work. For the example, change the label back in the editor. Ask for a reverse edit if the same file contains other work.
- **After committing**, use `git log -5 --oneline` to identify the change. With a clean working copy, `git revert COMMIT_ID` makes a new commit undoing that one. Replace `COMMIT_ID` with the actual short ID. Stop and ask for help if Git reports a conflict. Rebuild and repeat the checks.
- **To share source**, check `git remote -v` privately and confirm `origin` is your own intended repository. If you used the example branch, `git push -u origin clearer-server-button` uploads its commits. Review on GitHub before merging. Untracked files marked `??` are absent from a clone until you add and commit them. Review new source files and assets individually. Avoid bulk staging, forced pushes, hard resets and commands that delete untracked files.

**To continue in another AI chat**, paste the following request before leaving the current one. Save its answer privately alongside your notes.

> Write a handover for someone who cannot see this conversation. Include the goal, current branch and last commit, changed and untracked files, which edits were already present, decisions, exact build and test commands, observed results, unresolved issues and the next small step. Exclude private paths, credentials, server access details and personal locations. State whether anything was committed, pushed or deployed.

## Troubleshooting

| What you see | First thing to try |
| --- | --- |
| A command is unknown, or CMake cannot find a compiler | Open a new terminal after installing tools. Check the versions above. In Visual Studio Installer verify the C++ workload and Windows SDK. Try Developer PowerShell for Visual Studio. |
| CMake cannot find a library or the toolchain | Check the three paths in [setup](#install-the-tools-once) and run `& "$deps/vcpkg/vcpkg.exe" list`. Check that the packages say `x64-windows`. |
| Wrong generator, moved folder or stale build paths | Configure into `build/second-try` instead of `build`. Use that new folder in every subsequent build, test and executable path. Leave the old folder intact until the replacement works. |
| A model download fails | Use `-DMAPWALKER_VISION=OFF` for development. For production, solve the network or file issue and keep the hash checks enabled. |
| Build cannot write the EXE or changes seem missing | Close running development copies, rebuild and check the first error. Start the exact EXE you just built. Keep the files beside it together. |
| The game starts offline or a search fails | Check the [offline district](#loading-a-map) first. A working relay does not guarantee the third-party map or weather services are available. Run the local download test before changing code. |
| Wrong server, missing update or private room not found | Check the saved address, the terminal override and the full invite. Match client versions. A relay can work without an update feed. See [Windows updates](#windows-updates). |
| Port 8787 is already in use | Check for a relay you started in another terminal. Stop that instance with Ctrl+C before running the update feed test. |
| No audio or no other players | Start with **F8 → Test mic** and **Test speakers**. Verify the same room, location, microphone mode and [voice range](#proximity-voice-on-windows). |

**Protect saves while experimenting.** The installed game and development build can share preferences. Close both before copying files. In File Explorer enter `%LOCALAPPDATA%` and back up the relevant `MapWalker-` files to a private folder. The suffixes are `character.dat`, `plaza.txt`, `lobby.txt`, `server.txt`, `voice.txt` and `steam.txt`. To restore a choice, copy its backup back while the game is closed. Keep your editable Blender projects separately. The `maps/` cache in the working directory may reveal searched locations.

If you get stuck, tell your assistant which step failed, the command, the first error and what you already tried. Ask for a diagnosis before reinstalling tools or clearing files.

## Licence

MapWalker's original code, documentation and original game assets are available under the [MIT License](LICENSE). You can modify the game, run your own server, publish your own version and sell copies. Keep the copyright and permission notice with copies or substantial portions. The Windows installer includes the licence. If you distribute a ZIP or a separate server package, include `LICENSE` too.

Third-party materials retain their own terms. Keep the notices for bundled libraries and [CLIP](assets/CLIP-LICENSE). Check the credits and conditions for [maps and imagery](#map-data), [Tenerife survey data](#la-laguna-and-santa-cruz-de-tenerife), [elevation](#elevation-and-slopes) and [weather services](#live-weather) before redistributing data or running a commercial service. Get permission before including another player's creations in your release.

## Fork and release checklist

Choose how far you want to go. Each row adds work only if you need it.

| Goal | What you need |
| --- | --- |
| Experiment on one computer | A successful local build and a test branch |
| Invite others to review code | A reviewed commit in your own repository and a link to the branch |
| Play privately with friends | Matching builds and a private invite on a shared relay. You can use the existing public service. |
| Operate your own community | A domain and a [public HTTPS relay](#deploy-the-linux-relay). Players choose it under **L → Server**. |
| Publish independent game updates | Your own build identity, Windows installer, signing key and download service. Follow [Publishing an independent fork](installer/README.md#publishing-an-independent-fork). |

Before sharing a repository, review its history and files for credentials, private data, machine-specific paths and missing assets. Check permissions for code, artwork, data and third-party services. Preserve attribution and include the relevant notices. Test a new clone in a separate folder so ignored local files cannot hide missing dependencies. **A GitHub release alone does not update installed games.**

An independent build needs a **one-time manual installation** from a trusted source. Set the project's default server and public verification key in [distribution.h](distribution.h). Keep the private signing key on your signing machine. Give the fork its own installer identity before distributing it so it cannot accidentally replace the original game. Review shared settings paths if both editions will run on the same PC. Selecting a server changes where a client looks for updates. It does not grant trust to a new signing key.

Before a public rollout, test an upgrade on a separate Windows account or VM with the previous fork build installed. Check **Later**, verify the source shown, install the next version, reopen and check saved choices, lobby, voice and a private match. Keep the previous working code, installer and server configuration. If an update fails, pause distribution and investigate. A corrected client needs a higher version to reach players who already upgraded.

## Playing MapWalker

On first launch MapWalker tries to open a shared, zombie-free lobby at **Catedral de La Laguna**. Press **L** anywhere or click the arcade cabinet near spawn to open the game library. **MWGames** opens by default. Select a thumbnail for Zombie Survival, Sky Circuit, Dogfight or Street Circuit. Browsing a card leaves your current session unchanged. The Steam and Battle.net tabs open your installed games. **PC games** shows both launchers.

- **Play solo** starts survival on the current map or opens location selection for Sky Circuit or Street Circuit. Dogfight needs at least two players.
- **Invite lobby** advertises the selected game in your public lobby. Other players can see the game name and choose to join. Choose **Locations** before inviting if you want to change the host map.
- **Generate access key** creates a private room. For flights, select the map first. Share the ten-character key privately or use **Copy invite** to include the server. Guests choose **Join with key**, paste the key or full invite and select **Join room**. Use matching builds.

The lobby remains available to everyone who stays behind.

In the default overhead view, your character faces the mouse cursor while you move independently. **W** moves up the screen, **A** left, **S** down and **D** right, even when you rotate the camera. Hold **Shift** to run. In Zombie Survival, **left-click** to attack. The green dot turns red over a zombie, even outside attack range.

Press **V** during play to switch to first person. Move the mouse to turn and look up or down. **W/S** move forward and back, **A/D** strafe, and **Shift** runs. Aim with the centre crosshair and left-click to attack. You can move while firing. **F** collects supplies and **1–9** select weapons. **Esc** or **M** opens the menu and releases the mouse. Press **V** again to restore the previous overhead angle and zoom.

Hold the **middle mouse button** and move the mouse horizontally to orbit or vertically to tilt. This works on foot, in a car, on a bike and in a plane. In first person, dragging gives a temporary outside view. Release the button to return to your original aim.

In overhead view, rotate with Q/E and zoom with the wheel. Press C to toggle a close-up of Flux. Use Q/E to see the outfit from different angles. The bottom-right radar in both social play and Zombie Survival rotates with the camera. The compass ring highlights north in gold. The white arrow shows your facing or vehicle heading, including when you orbit the plane. Blue marks mapped water, green marks land and dark areas are outside the loaded map. Click **+** or **−** to change the radius from 25 to 750 metres, or use the **=** and **-** keys. In first person, hold **Left Alt** to release the cursor for the buttons.

The clock above the radar follows local time when live daylight data is available. Press either bracket key to switch to manual time and F9 to return to local time. The offline clock starts at 09:00. In manual or offline mode one real second advances one game minute during active play. Tap `[` to rewind 15 minutes or `]` to advance 15 minutes. Hold either key to move three game hours per second after a short delay. The accelerated clock pauses in the menu, while the game is unfocused and after victory or defeat. Changing the time affects lighting and leaves combat speed unchanged. Press M to open the menu and Escape to toggle it. Close the window to quit. Closing the game waits for pending requests. A map request can take 40 seconds, plus one lighter retry after a temporary network failure or incomplete response.

In third person, foreground buildings automatically disappear when they block the area around your character. Zooming out widens the clear area to a maximum of six metres on each side. Slate-grey footprints mark the ground where hidden buildings still block movement. Walkable passages stay clear. Hidden buildings still block shots and cast shadows. Run `MapWalker --smoke alley` to preview the effect in a narrow gap.

## Lobby vehicles

In a local, public or private social lobby, stand on open ground and press **1** for a compact hatchback or **2** for a vintage trail bike. You start in the vehicle. If the area is too narrow, move into the street and try again.

| Control | Action |
| --- | --- |
| W / S | Accelerate or brake and reverse |
| A / D | Steer left or right |
| Space | Brake to a stop |
| F | Park and get out, or get back in beside your parked vehicle |
| V | Switch between first person and your previous outside view |
| Q / E or middle mouse drag | Look around in first person and release to face forward, or orbit outside |
| Mouse wheel | Zoom outside |

Each player has one personal vehicle. Selecting another replaces the parked one. Lobby players see occupied vehicles. Parked vehicles stay local and clear on location or mode changes. The map streams as you drive. If terrain ahead has not loaded, stop at the boundary until it is available. Leaving the vehicle restores your walking view. Zombie Survival keeps its weapon controls and remains on foot.

### Street Circuit

Press **L → MWGames → Street Circuit**, choose **Car** or **Bike**, then select **Play solo** or **Generate access key** and pick a location. **Invite lobby** races on the current map. The host shares the same route with all racers. You can switch to a car with **1** or a bike with **2** during the countdown.

Follow the arrows and pass through the gold gates in order to complete one lap. Blue gates show upcoming turns. Use **W/S** to drive or reverse, **A/D** to steer, **Space** to brake and **V** to change view. **F** returns you to the last checkpoint while the clock keeps running. After the finish, the host or solo driver can press **R** to race the same route again.

The course needs a closed loop of drivable streets inside the selected 500 m district. If none fits, try a nearby town centre or the offline district.

### Flight games

Press **L → MWGames** and select **Sky Circuit** or **Dogfight**. For a solo race or a private room, search for a place, enter coordinates, pick a preset or fly from the current map. The offline district works too. You start airborne after a countdown, without needing an airport.

For multiplayer, choose **Invite lobby** or **Generate access key**. The host selects **Start flight** when all 2–4 pilots are ready.

- **Sky Circuit** generates 14 hoops for each round. Fly through the gold hoop in the direction of the course. Blue hoops show upcoming turns. **F** returns you to the last checkpoint while the timer keeps running. Finish against the clock solo or beat the other pilots to the final hoop.
- **Dogfight** requires at least two pilots. Aim the nose reticle at another plane and hold **Space** to fire. Three hits shoot down a plane. Respawning pilots have three seconds of protection and cannot fire until it ends. First to three shootdowns wins.

Use **W/S** for speed, **A/D** to turn, **Down/Up** to raise or lower the nose, **Left/Right** to roll and **V** to switch views. **M** pauses solo play or opens the multiplayer room while flight continues. After the finish, the solo pilot or host can press **R** for a new round.

### Flying a light plane

In a social lobby, select a location near a mapped runway. Look for a high-wing plane and a low-wing **Cessna 400** on clear runways, taxiways or near airport points. Walk up to either cabin and press **F** to board that aircraft. Beside the high-wing plane, **3** also selects a Cessna 400 in its place. Both use the same flight controls and speeds. Boarding replaces your previous personal vehicle. After parking, press **F** to reboard the same aircraft. Maps cached before the flight update may lack airport data. See the cache refresh instructions below.

- Hold **W** and **Down arrow** together. The plane lifts off at about 65 km/h. Release **Down** at the pitch you want to hold.
- **Down** raises the nose and **Up** lowers it. Hold either arrow to pitch through a full 360° loop. With the wings upright, release the opposite arrow at **0°** to level out.
- In flight, hold **Left/Right** to roll around the nose. A full roll takes three seconds. Release to hold the bank, or combine roll with **Down** to fly a barrel roll. Gain altitude first and return the wings upright before landing. Other players using the updated client can see your loops and rolls in public plazas and private social rooms.
- Use **A/D** to turn and **W/S** to adjust speed up to **230 km/h**. The display shows pitch, roll and height above ground (AGL). Below 65 km/h the plane sinks. Flight assistance limits climbs to 5,000 m above terrain and helps clear obstacles. Touching down on mapped water returns you on foot to the original starting point of the current lobby map.
- Press **V** to switch between the cockpit and your previous outside view. In the cockpit, hold **Q/E** or drag with the middle mouse button to look around. Release to face forward. Outside, use **Q/E** to orbit and the wheel to zoom. Keep flying while nearby sections load. A **~** before the AGL reading means the ground height is estimated. Taxiing and landing require detailed coverage under both wings.
- Line up over clear ground and use **Up arrow** to set a gentle descent. Ease the nose toward level just before touchdown. Release the throttle, hold **Space** to brake and press **F** once stopped. **S** reverses on the ground.

Use `MapWalker --smoke plane` in a scratch folder to preview the plane on a runway and in flight. Use `MapWalker --smoke roll` to see each quarter turn at full speed. Use `MapWalker --smoke region` for an offline preview of synthetic ridges and a coastline, or `MapWalker --smoke region-ground` for a first-person view. Use `MapWalker --smoke plane-edge` in a separate folder to preview an outbound and return crossing with downloads paused.

Use `MapWalker --smoke vehicles` in a scratch folder to inspect the models and rider pose.

## Installed Steam and Battle.net games on Windows

Press **L**, then **PC games**. Filter by Steam or Battle.net, search by title, scroll between pages or choose **Favourites** or **Recent**. Select a card and choose **Play on Steam** or **Play on Battle.net**. The selected launcher handles account access, updates and launch prompts. Refresh after installing or removing games.

MapWalker reads local Steam manifests across library folders and uses cached covers when available. For Battle.net it checks Windows installation records and local game files. Only recognised product codes are offered. Installed titles can include tools and games associated with another account. The list, covers and launch history stay on your PC. Favourites and recent launch requests are saved in `%LOCALAPPDATA%\MapWalker-steam.txt`.

**Talk while playing**

1. In a public lobby, open **PC games** and select **Invite lobby to voice**. Anyone in the lobby can join. Other players on v1.9.0 or later press **L** and choose **Join P1 voice party** (the player number varies).
2. Each player launches their own game. Join the same match using the game's own multiplayer controls. A voice invitation never starts another player's game.
3. **Open mic** keeps transmitting while MapWalker is minimised for Steam or Battle.net, including while waiting for the game to open. With **Hold T to talk** selected, hold **F10** in PC games and during external play. Press **F8** in MapWalker to change modes or mute yourself. Public proximity chat is disabled while playing externally. In a private social lobby, the usual 25 metre range applies.
4. MapWalker stops rendering while minimised. It restores when Steam reports the game has stopped. For Battle.net, return using the taskbar. You can also return manually if launch is cancelled or exit detection is unavailable. The host can choose **End voice party**.

For a local scan without launching anything, run `MapWalker.exe --check-games` for both launchers or `MapWalker.exe --check-steam` for Steam alone. Run `python assets/test_steam.py build/Release/MapWalker.exe` for synthetic multi-drive tests.

## Windows updates

Install 1.9.27 manually if you have a version older than 1.6.0. While the starting map loads, MapWalker checks `/downloads/latest.txt` on the startup multiplayer server (default `https://mapwalker.guivi.one`). It downloads the installer from that same server. The prompt shows the source. A missing or invalid feed skips the update without switching servers. If a newer release is available, MapWalker asks before joining the lobby. Choose **Download & install** to start the download or **Later** (Esc) to continue and check again on the next launch. On v1.9.0, open **L** then **Locations** to see the update prompt. You can cancel the download. After verification, the game exits and Windows Installer opens. Complete setup and reopen MapWalker. If the service is unavailable, the game still works offline.

## Public plaza

MapWalker loads your public home and joins automatically. No invite or account is required. Each four-person plaza groups players who chose the same map centre on the same relay. Full plazas get another instance. Press **Esc** during startup loading for a local district. If the relay is unavailable, the local lobby still supports the library and solo play.

**Travel together or independently.** In a public lobby press **L**. In a private social lobby press **M**. Choose **Locations** and select a preset, search result or coordinates. You keep your seat, invitations and saved home. Other players stay on their maps. Choose the same destination to meet and use proximity voice within 25 metres. Party voice works across destinations. Your destination coordinates are shared with the relay and room members. **Lobby map** returns you to the original meeting point. Cancelling or failing to load keeps the previous map.

**Change your public home.** Travelling does not change where MapWalker starts. Press **L** and choose **MWGames → Zombie Survival → Play solo** to start there. To make it your public home, reopen **L** then **Locations** and choose **Save current map and join**. **Reset to La Laguna** restores the original home. The Windows preference is stored in `%LOCALAPPDATA%\MapWalker-plaza.txt`. Your selected map centre is sent to the relay when joining. Private lobby preferences are separate.

**Play together.** Press **L** or **M** to open the library and select a game in **MWGames** and choose **Invite lobby**. Visitors select **Join** beside the player number and title. The organizer chooses **Start survival** or **Start flight** when everyone has joined. The game starts on the organizer's map, including after travel. Press **M** during the game to return to the public lobby. Leaving as party leader closes the match. Players rejoin the available public lobby at their saved location. They may enter different instances if one is full.

**Talk.** Open mic is the default. Players within 25 metres can hear you in the public lobby. The organizer switches to party voice when the first player joins. Party members can talk in the waiting room, library and game regardless of distance. If you choose push-to-talk, release and press **T** again after switching channels. A muted microphone stays muted. Use **F8** to test devices. Your selected .mwc file is shared with everyone in your public lobby and any party you join.

Use the [updated relay](server/README.md#upgrading-an-existing-relay-for-the-public-plaza). Anyone in a plaza can hear nearby speech and join an advertised party. Use private invites for friends.

## Private social lobby

Press **L** and choose **Private rooms**, then **Create social lobby**. Opening Private rooms leaves the public lobby. Copy the private invite, send it to your friends and select **Enter lobby**. Friends paste the invite into the **Join with an access key** field and select **Join room**. Use matching clients with lobby support. The existing relay supports four people per room.

The first private lobby opens at **Catedral de La Laguna**. To change your default, load a district, press **M**, open **Private rooms** and select **Use current map**. **Reset to La Laguna** restores the cathedral. The preference is stored in `%LOCALAPPDATA%\MapWalker-lobby.txt` on Windows. Joining someone else's room uses their map without changing yours. The saved preference is a location. Each new room has its own invite.

Walk around with **WASD**, switch views with **V**, and speak hands-free with nearby players by default. **F8** opens sound controls. The lobby has no zombies, weapons, pickups or combat. Press **M** to reopen the room menu. The host can choose **Start zombie survival here** and later **End match and return to social lobby**. Switching resets the match and moves everyone to the spawn area in the same district. The invite stays valid until the host closes the room.

## Online co-op

Use matching MapWalker 1.9.27 clients and a running [Linux relay](server/README.md). Each player connects outbound to the relay. The host can play behind a home router without opening ports.

1. Choose a character. The host chooses a location, then presses **M** and selects **Private rooms**. The default host location is Catedral de La Laguna. Choose Offline district for a match without geographic data.
2. The host clicks **Create survival game**, then **Copy invite**. This starts a fresh team game on the current district and shares its location with the relay and guests. The default relay is `mapwalker.guivi.one`. Edit **Relay server** for this session or use **L** > **Server** to save a different default.
3. Friends paste the full invite into the **Join with an access key** field and click **Join room**. A ten-character code alone works when both players use the same relay.
4. Once the lobby shows everyone ready, the host selects **Start match**. Up to four survivors share team HP, weapon unlocks, ammunition, supplies and zombie waves. The host controls time and can press **R** to restart after defeat or victory.

You can walk beyond the starting district together or split up. Players joining a match in progress start near the host. Press **M** to return to the room, copy the invite or leave. The match continues while the menu is open. The host must stay connected. Leaving returns you to a local lobby. Public visitors can form groups through the separate plaza.

## Proximity voice on Windows

Open mic transmits without a key in MapWalker lobbies and co-op games by default. Saved microphone choices are preserved. Select **Hold T to talk** in **F8** sound settings for push-to-talk. Nearby players hear full volume within
two metres. Voices get quieter as you move apart and fall silent at 25 metres.
The HUD shows your mic status. The public library and party menus also use your selected microphone mode. PC games use the same mode, with **F10** for push-to-talk. Sound settings pause transmission. Losing focus pauses it outside an active external game session.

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

To [host your own relay](server/README.md#public-deployment), deploy the `server/` directory. Each player can press **L**, choose **Server**, enter the same HTTPS hostname (for example `play.example.org` or `play.example.org:8443`) and select **Save & join**. This checks the relay before saving the choice and joining its public lobby. End any active party first. Choose **Use default** then **Save & join** to return to `mapwalker.guivi.one`.

On startup, a nonempty `MAPWALKER_SERVER` environment variable takes precedence over the saved hostname in `%LOCALAPPDATA%\MapWalker-server.txt` (under `$HOME` on other platforms). Private invites don't change that file. A failed connection leaves you offline. The next startup uses this same selection for Windows updates. Changing servers preserves the installed build's trusted signing key. For independent releases, see [publishing a fork](installer/README.md#publishing-an-independent-fork).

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

You can skip this whole section for local development and ordinary play. A **VPS** or **VM** is a rented computer that stays online. A **domain** gives it a memorable address. **DNS** points the name at the computer. **SSH** lets you type commands on it, and **SCP** copies files. **Docker Compose** runs the Python relay and Caddy. Caddy handles HTTPS and sends game traffic to the relay.

**Use a fresh Ubuntu 24.04 server you control.** A domain, server and traffic may cost money. Decide who pays, maintains backups and handles outages before creating them. For a running service, go to [Updating the relay](#updating-the-relay). The fresh installation steps can overwrite an existing configuration.

1. In your hosting provider's dashboard create an Ubuntu 24.04 x64 VM with a public IPv4 address. Note its IP, login username and the provider's SSH host fingerprint. Use the provider's SSH key setup. If you need a new pair, run `ssh-keygen -t ed25519 -f "$HOME/.ssh/mapwalker"` on Windows with an existing `.ssh` directory and a new filename. Choose a passphrase. Give the provider only the `.pub` file. Keep the other file private. Use `$HOME/.ssh/mapwalker` as the key path below if you made this pair.
2. In the provider's network settings and Ubuntu's firewall, allow incoming TCP 80 and 443 for web traffic. Restrict SSH on TCP 22 to your administrator IP where possible. Keep 8787 private. Confirm SSH access before tightening rules. Check the public subnet has a route to the internet.
3. At your DNS provider create an **A record** for a name like `play` pointing at the VM's IPv4 address. Replace `play.example.org` throughout with the real hostname. Run `nslookup play.example.org` in Windows and check the IP matches. Remove any incorrect IPv6 record for that hostname or configure IPv6 correctly.
4. Open PowerShell in the project root. Check `ssh -V` and `Get-Command scp`. If missing, install the Windows OpenSSH Client optional feature. Substitute your username, domain and private key path below. Compare the host fingerprint with the provider's record before accepting the first connection. If you cannot verify it, stop and ask the provider.

```powershell
$Target = 'ubuntu@play.example.org'
$Key = "$HOME/.ssh/mapwalker"
ssh -i $Key $Target 'mkdir -p ~/mapwalker'
scp -i $Key server/relay.py server/Dockerfile server/Caddyfile server/compose.yaml server/test_relay.py "$($Target):mapwalker/"
ssh -i $Key $Target
```

The final SSH command opens a terminal on the remote computer. Run the following block there. It uses Ubuntu packages on a fresh VM. If Docker is already installed, check `sudo docker compose version` first and skip installation when it works. Avoid mixing package sources. The [Docker Ubuntu guide](https://docs.docker.com/engine/install/ubuntu/) describes an alternative installation.

```bash
sudo apt update
sudo apt install -y python3 docker.io docker-compose-v2
sudo systemctl enable --now docker
cd ~/mapwalker
python3 -B test_relay.py
printf 'MAPWALKER_DOMAIN=%s\n' play.example.org > .env
sudo docker compose config --quiet
sudo docker compose up --build -d
sudo docker compose ps
sudo docker compose logs --tail=30 https relay
```

Expect the tests to say `OK` and both services to show as running. Use `exit` to return to Windows. To inspect problems later, reconnect with `ssh -i $Key $Target`, run `cd ~/mapwalker` and repeat the last two commands.

Caddy requests and renews the HTTPS certificate. Keep its named volumes across deployments. If certificate validation times out, check DNS, the subnet's security list and the internet gateway. Both containers can be running while public access is blocked.

From Windows, verify the public relay with an intentionally invalid room code.

```powershell
curl.exe -i --data-binary '0000000000' https://play.example.org/v1/join
```

Expect HTTP 404 with an empty body and the `X-MapWalker-Relay: 1.8.0` response header. The relay version is separate from the game version. In **L → Server**, enter your domain and choose **Save & join**. For an end-to-end check, create a private room, join from a second client and start a match. See [relay checks](server/README.md#checks) for local automated tests.

### Updating the relay

Back up the running configuration, relay files and downloads privately. Note the known working revision. Schedule relay restarts between matches. For character sharing, merge the separate
`/v1/character` proxy route (65588 bytes) and the relay memory and process limits
from [compose.yaml](server/compose.yaml) before rebuilding. See the
[relay upgrade notes](server/README.md) for capacity and verification. For the voice upgrade, first merge
`/v1/talk` and the 13037-byte request limit from [Caddyfile](server/Caddyfile)
into the live proxy and restart the HTTPS service. For a Python or Dockerfile update, use the same PowerShell variables and run from the repository root.

```powershell
scp -i $Key server/relay.py server/Dockerfile server/test_relay.py "$($Target):mapwalker/"
ssh -i $Key $Target 'cd ~/mapwalker && python3 -B test_relay.py && sudo docker compose up -d --build --no-deps relay && sudo docker compose ps'
```

Preserve `.env`, `downloads/` and `compose.override.yaml`. Merge any proxy changes into the deployed `Caddyfile` so the download route survives. Publishing a client alone requires no relay rebuild. If a relay-only change fails, restore the backed-up relay files, repeat the relay tests and rebuild just that service. Check the HTTP probe and join a room again.

## Build and publish the Windows client

This procedure is for an authorised release maintainer. For your own edition first follow the [fork setup](installer/README.md#publishing-an-independent-fork), including its custom signing key name. For a local test installer stop after Build. The next step contacts the remote server even with `-CheckOnly`. The final step changes the public download.

### Prepare the installer tools

Follow the [Windows build prerequisites](installer/README.md#rebuild). If you have only built the local preview, enable vision and rebuild first. **WiX** creates the Windows installer. **NuGet** supplies its tools. If you already have the two files checked below, skip the restore. Otherwise install the [.NET 10 SDK](https://dotnet.microsoft.com/download/dotnet/10.0) and open PowerShell 7 in the project root. Paste this whole block together. The small project under `build` only downloads the two tools.

```powershell
@'
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup>
  <ItemGroup>
    <PackageDownload Include="WixToolset.Sdk" Version="[6.0.1]" />
    <PackageDownload Include="WixToolset.UI.wixext" Version="[6.0.0]" />
  </ItemGroup>
</Project>
'@ | Set-Content -Encoding utf8 .\build\wix-tools.csproj
dotnet restore .\build\wix-tools.csproj
Test-Path "$HOME/.nuget/packages/wixtoolset.sdk/6.0.1/tools/net472/x64/wix.exe"
Test-Path "$HOME/.nuget/packages/wixtoolset.ui.wixext/6.0.0/wixext6/WixToolset.UI.wixext.dll"
```

Expect both paths to return `True`. If your NuGet cache is elsewhere, check that location and pass its path with `-Packages` to Build.ps1.

### Create a local installer

The sample shows this checkout’s version. Set a new version in `version.h` before publishing and update the example to match. Building again with the same version replaces the local MSI for that version. Keep published packages and manifests in a separate archive.

```powershell
$Version = '1.9.27'
./installer/Build.ps1 -Version $Version
```

### Publish to your server

The publisher requires a trusted SSH host entry and a remote user with noninteractive sudo access to Docker. Use the same `$Key` and `$Target` as in the server setup. Confirm the address matches your deployment. The commands below use the original signing key name. **For a fork**, add `-SigningKeyName 'MyFork.UpdateSigning.v1'` to both Publish.ps1 calls, substituting your own key name. Run the preflight in the same PowerShell window.

```powershell
./installer/Publish.ps1 -Version $Version -Key $Key -Target $Target -CheckOnly
```

Only run the next command when you intend to publish to that server.

```powershell
./installer/Publish.ps1 -Version $Version -Key $Key -Target $Target
```

1. **Build** creates `build/dist/MapWalker-1.9.27-x64.msi`. The MSI is unsigned. Set the new three-part version in `version.h` before building and keep the WiX upgrade code unchanged.
2. **CheckOnly** signs the version, byte count and SHA-256 with the Windows user key `MapWalker.UpdateSigning.v1`, verifies them with the built client and confirms the local file and remote configuration without uploading. The publisher checks the server's configured domain against `distribution.h` and uses that hostname for HTTPS verification, even when SSH uses an IP address.
3. **Publish** uploads the MSI to a temporary file over SCP and checks its SHA-256 on the VM. The first run backs up the Caddyfile, adds a download route and mounts `$HOME/mapwalker/downloads` read-only in Caddy. Run the first publish between games because Caddy may briefly restart. The script stops for manual review if a Compose override already exists before setup.
4. **Verify and share** only after the script prints `Verified download`. It downloads the public MSI over HTTPS and compares its SHA-256 with the local build. Anyone with the URL can download it. Older versions remain available under their own filenames.

If you also publish to the original update server, the URL will be `https://mapwalker.guivi.one/downloads/MapWalker-1.9.27-x64.msi`. After verifying the public MSI, Publish.ps1 atomically replaces the signed update manifest. Select the published server or set `MAPWALKER_SERVER`, then run `build/Release/MapWalker.exe --test-update-feed` to download and verify the current release without launching Setup. A Git tag alone does not upload an installer.

## Loading a map

The animated route appears while MapWalker loads Catedral de La Laguna from the cache or downloads the map. Press **Esc** during startup to skip to the offline district. MapWalker also falls back to that district if the map fails to load. After you choose a location, the menu shows its name, elapsed time and current loading stage. The moving dot indicates activity. It can repeat while a download is pending. Press **Esc** or choose **Explore while loading** to keep playing on the current map while the new one loads. A smaller indicator stays visible until the game switches maps or reports an error. Choose **Cancel loading** in Locations to keep the previous map and search results. Temporary connection failures and incomplete downloads get one automatic retry. Validated maps, elevations and search results are saved using temporary files to protect existing cache entries.

Run `MapWalker --smoke default` to preview the default starting view. Run `MapWalker --smoke loading` in an empty directory to capture startup, loading and entry into the offline district as `startup.png`, `loading.png` and `loaded.png`.

## Live weather

Live weather is on by default for geographic maps. [Open-Meteo](https://open-meteo.com/) provides current model estimates without a personal key. MapWalker converts these into local lighting and precipitation effects. Data is attributed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The default free endpoint is for [non-commercial use within service limits](https://open-meteo.com/en/terms).

To use OpenWeather instead, set `OPENWEATHERMAP_API_KEY` before starting MapWalker or put the key alone on the first line of `openweathermap.key` in the working directory. The environment variable takes priority. Git ignores the project root copy. Keep the key out of distributed builds. Restart after changing the key.

On geographic maps the upper-left panel shows current conditions and Celsius temperature with the active provider name. The game sends the player's map coordinates over HTTPS when play starts, then every ten real minutes or after moving two kilometres from the last lookup. Cloud cover changes the sky, direct light and shadows. Wind carries clouds, rain and snow. Reduced visibility adds distance fog. Rain darkens surfaces. Snow builds up in patches on ground and roofs, with less settling on steep slopes. On arrival, the first live report sets existing ground cover even under clear skies. The panel shows estimated snow depth in centimetres when present. Open-Meteo provides modelled snow depth, including when OpenWeather supplies current conditions. With an OpenWeather key, both services receive the location. Snow depth can differ from local conditions. If depth is missing, existing cover persists and the game estimates changes from precipitation and temperature. Accumulation and thaw run in real time between reports. Roof coverage is estimated and melts faster. Later reports adjust cover gradually across streamed sections. Run `MapWalker --smoke snow` in a scratch folder to capture six stages from existing cover through snowfall and thaw. Changing the game clock does not fetch historical weather.

Players and upright zombies leave alternating footprints in snow. Zombies take shorter, wider steps. Tracks remain while the snow is undisturbed. About one centimetre of fresh snow fills a print, even at full ground cover. Melting snow reveals the underlying ground. The game retains up to 2,048 prints per encounter and draws nearby tracks. Run `MapWalker --smoke footprints` in a scratch folder to capture fresh, partly covered and buried tracks.

From the project root, run `./build/Release/MapWalker.exe --weather 28.488871 -16.316197` to test La Laguna without opening the game. If the HUD says "Check API key", verify that the key is active and has access to Current Weather Data. Temporary connection errors show "Unavailable" and retry after two minutes.

## Custom Blender characters

Open **Character** and choose **Creator Kit / Import**. **Save Creator Kit** makes a new folder in the location you select, even offline. It includes Flux.blend, export_character.py, CharacterKit.txt and [AGENT.md](assets/AGENT.md). **Open Creation Guide** opens the Blender instructions. **Copy AGENT.md** copies the instructions for an AI assistant to the clipboard. Give your assistant the saved kit folder as well.

Choose **Import Character** to preview an .mwc file or drag one onto the character roster. **Space** toggles walking, **left Shift** previews running while walking, and **Tab** switches between the import and the roster. Confirm with **Enter** or cancel with **Esc**. Confirming a custom character saves a local copy of the model and its animations. Moving the original export will not affect the saved copy. To update the model, import the new export and confirm again. In public lobbies, library parties and private co-op the selected .mwc is shared automatically with all room members, including late joiners. The original Blender project and filename stay local. Other players see Flux until their game has validated the character, or if their game or relay lacks character sharing. Only use models you are comfortable sharing.

Use the **CharacterKit** folder beside the executable or [follow the creator guide](assets/CharacterKit.txt). Save a copy of [Flux.blend](assets/Flux.blend), edit the meshes and animate the joints. Run [export_character.py](assets/export_character.py) in Blender to create the shareable file. Both the exporter and the game check the standing model and every animation frame. The standing height range is 1.60-2.20 m. The game uses custom cycles for forward unarmed movement in third person and its own rig for combat and other poses.

For a regression check, run these commands from the repository root with Blender on PATH.

    blender --background --disable-autoexec assets/Flux.blend --python-exit-code 1 --python assets/export_character.py -- build/Flux.mwc
    python assets/test_character.py build/Release/MapWalker.exe build/Flux.mwc

## Choose a character

In the public or local lobby, click **Character** below **Game library** or press **F2** in either camera view. You can also select **Character** at the top of the game library or in **Locations**. Click a portrait or use the arrow keys. Hold **Q/E** to turn the preview and press **Space** to toggle walking. Click **Select** or press **Enter** to confirm. **Esc** cancels. Resume the game or choose a location.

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

The radar rotates with the camera. Gold squares mark weapons, gold rings highlight new unlocks, orange bars mark ammo, green crosses show health packs and red dots mark zombies. A ring around a zombie means it is chasing you. The radar starts at a 55-metre radius and keeps distant enemies on its rim. Run `MapWalker --smoke patrol` for an overview of a live wave.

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
| 5 | — | 2 | 20 + 30 | +20% |
| 6 | Lewis gun | 2 | 20 + 30 | +25% |
| 7 | — | 2 | 30 + 40 | +30% |
| 8 | M249 Minimi | 3 | 30 + 40 | +35% |
| 9 | Grenade launcher | 3 | 40 + 50 | +40% |
| 10 | — | 3 | 30 + 40 + 50 | +45% |

Each level adds 5% of base ranged damage. The game applies the bonus after range or blast falloff and rounds to the nearest whole point. Melee damage stays constant. The host controls drops and damage for everyone in co-op.

Run `MapWalker --smoke packs` or `MapWalker --smoke level` in an empty directory to capture the supply models or level start in `smoke.png`.

## Continuous walking

Continuous walking works in public plazas, private social lobbies, local exploration and both solo and multiplayer survival. Players, enemies, pickups and projectiles share one coordinate system across section boundaries. Use matching clients when exploring together. The relay receives player positions relative to the starting point so proximity voice works across section boundaries.

As soon as play starts, MapWalker prepares the eight surrounding 500 m sections in the background. Together with the starting section they cover 1.5 km × 1.5 km. The window follows you as you move. Sections within 200 m of an approaching edge or corner take priority over distant ones on foot. The HUD shows your current coordinates. You can cross a loaded edge without respawning or reopening the menu. The offline district repeats without network requests.

Boarding a plane prioritizes the direction of travel and lets the game prepare one extra section beyond the window along your heading. When play starts on a geographic map, a separate background task prepares an 80 km × 80 km regional elevation grid from cached or downloaded Terrarium tiles. The grid refreshes after moving 5 km along either axis. First-person and flight views use visible portions of this grid, with samples spaced from 125 m nearby to 2 km near the horizon. In clear conditions the terrain fades into haze by 34 km. Elevation and slope influence the distant colours. Vegetation and fields are procedural estimates. The regional mesh estimates sea from elevation and uses a flat fallback if the tiles are unavailable. When you fly ahead of the detailed map, flight assistance uses the regional ground estimate and keeps the plane airborne. Only detailed sections supply buildings, trees, mapped water landings and radar coverage.

Each camera pass skips sections, terrain batches and scenery outside its field of view. Within the loaded neighbourhood, apparent size controls detail. Large roofs and tree crowns remain visible in the distance. Windows, trim, branches and shoreline objects resolve as they cover more pixels. Ground textures soften at shallow angles. The renderer keeps visible sections’ road and terrain geometry on the GPU and reuses it when crossing a section boundary.

In flight on geographic maps, a background worker also requests a 16.4 km square overview from the configured Overpass provider. It caches the response in `maps/flight/` and refreshes coverage after about 4 km of travel along either map axis. The overview shows major roads, built-up areas, woods, inland water and lighting where mapped. It uses an 8 m grid with filtered colours for distant features. Individual roof patterns are illustrative. Only closed ways supply land-use polygons, so some complex areas may be absent. When the overview is missing or unavailable, regional elevation and estimated land cover still work. The overview has no effect on collision, landing, radar or multiplayer state.

The chase view tilts down as you climb. The flight view uses surface weather to estimate a drifting cloud layer roughly 700–1,200 m above ground. Rain and snow fade out as you climb through it. The cloud height is a visual estimate.

### Street lighting

New street downloads include OpenStreetMap `highway=street_lamp` points. A road marked `lit=yes` receives a soft pool of light along its length. Unmarked roads and `lit=no` roads receive no automatic lighting. Older cached sections may lack lamp points. A mapped lamp still lights its surroundings independently of the road tag.

For a local inventory, put one or more `.geojson` files in `maps/lights/` under the working directory and restart MapWalker. Use a WGS84 GeoJSON FeatureCollection with Point or MultiPoint geometries in longitude, latitude order, one position per lamp. The loader reads coordinates only and merges locations within 1.5 m in street sections. Reproject municipal exports in other coordinate systems before importing them. Local files stay on your computer. Light intensity and pole height are visual estimates.

### Section loading

The game keeps the current section and up to eight neighbours in memory, plus the extra section when piloting. It also retains the starting section for water respawns. In multiplayer survival the host also keeps sections around each teammate for combat and collision checks. A single background worker fetches nearby sections, including elevation tiles where needed. A slow download can temporarily stop ground travel at an edge. You can still walk elsewhere. Failed sections retry after five seconds while you remain nearby, doubling the delay up to one minute. Selecting another destination discards obsolete results. Cached files remain on disk until manually removed.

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

Elevation credits are listed in [Mapzen terrain attributions](https://github.com/tilezen/joerd/blob/master/docs/attribution.md). US terrain uses USGS 3DEP, with global GMTED2010 and SRTM courtesy of the U.S. Geological Survey. European terrain uses EU-DEM layers produced using Copernicus data and information funded by the European Union. UK terrain data © Environment Agency copyright and/or database right 2015. All rights reserved.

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

## Graphics and performance checks

Run `MapWalker --benchmark` in an empty directory to measure uncapped frame times for the offline street, pond, overhead district, first-person avenue and flight. The last two views have nine sections loaded. Each view warms up for six frames and measures 36 frames at 1280 by 800, then saves a screenshot. The reported render and shadow times measure CPU submission, including any driver waits. The benchmark excludes live encounters and network downloads. Normal play retains the 60 FPS limit.

Use `--smoke streetlights` for a synthetic night street and `--smoke region` or `--smoke region-night` in separate folders to inspect the same synthetic terrain and coverage in flight. `--check-flight-overview LAT LON` counts covered texels and can download an uncached overview. `python test_download.py build/Release/MapWalker.exe` tests the importer, local lamps and offline replay with a local HTTP fixture.

Run `MapWalker --check-layers` with a graphics context available to check road and footpath pixels across 24 overhead views and check that first-person roads disappear behind ridges while remaining visible on open slopes. The same test samples asphalt during six first-person walks near tile edges, including distant road surfaces, to catch flashes of underlying paving. Run `MapWalker --smoke 44.2704946 -71.3033045 0.58 firstperson -0.32` to inspect terrain from the New Hampshire summit with yaw and pitch in radians. For visual inspection, `MapWalker --smoke 48.853 2.3499 0.58 115` captures Paris with yaw in radians and an orthographic view height in metres.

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

The three infected officers belong to fictional units. Their uniforms and emblems are original to MapWalker. Each level shuffles the eight character types. Any officer can appear from level one, and a full set appears once the wave has at least eight zombies. The three officers keep the same five attack slots, with different poses and timing around the shared contact frame. Municipal Patrol uses a backhand, diagonal hammer blow, collar grab, sideways rake and side snap. Metropolitan Response uses an elbow hook, two-arm shove, clinch bite, straight rake and forward snap. Rural Guard uses a rising swipe, two-fist chop, twisting bite, upward rake and twisting snap.

Each file in `assets/zombies` pairs an editable Blender rig with a GLB containing three movement loops, two idle loops, five attacks, three hit reactions and three deaths. Each attack lasts one second, with contact at frame 14 of 30. Open a Blender file, select the armature and choose an action in the Dope Sheet's Action Editor. The timeline starts at zero and defaults to the Walk length. Set the end frame to the last key of the selected action to preview the whole loop. Export all actions with vertex colours at 30 fps. Running `blender --background --factory-startup --python-exit-code 1 --python assets/zombies.py` regenerates and overwrites all eight pairs. Append `-- MunicipalPatrol MetropolitanResponse RuralGuard` to rebuild only the officers. Rebuild to copy the GLBs beside the executable.

The game uses one `Zombie` per independently posed instance with an active graphics context. Call `load` once with the kind and a compatible shader, `pose` with the motion and elapsed seconds, and `draw` with a position and heading in degrees. The caller controls translation. Keep the shader alive until the instances are destroyed.

Run `python assets/test_zombies.py` to verify all 128 exported clips and compare officer attacks. Run `MapWalker --check-officers` for close-ups of the three new rigs. With a graphics context, `MapWalker --check-zombies` renders one PNG per mode. `MapWalker --preview-zombies` writes 768 numbered PNGs at 24 fps. Use `MapWalker --preview-reactions` for just the 288 hit and death frames. Run these commands in an empty output directory.

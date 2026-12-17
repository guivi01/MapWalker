# MapWalker

A C++17 walking prototype with an angled orthographic camera. Start MapWalker and choose **Offline district** for a fictional neighbourhood, select a city preset, or paste decimal latitude and longitude such as `51.5115, -0.128` and press Enter. You can also type or paste a place, landmark, postcode or street address. Press Enter to search, then click one of up to four matches or use Up/Down and Enter. Clear resets the field.

Flux faces the mouse cursor. **W** moves forward toward the cursor, **S** moves backward, and **A** and **D** strafe to Flux’s left and right. Hold **Shift** to run. **Left-click** to attack. The green dot turns red over a zombie, even outside attack range.

Rotate with Q/E and zoom with the wheel. Press C to toggle a close-up of Flux. Use Q/E to see the outfit from different angles. Hold [ or ] while walking or standing still to rotate the sun. Press M to open the menu and Escape to toggle it. Close the window to quit. Closing the game waits for pending requests. A map request can take 40 seconds, plus one lighter retry after HTTP 502 or 504.

## Search

Submitting a text query sends it to [Photon](https://github.com/komoot/photon) at https://photon.komoot.io/api/. Searches require internet access. No queries are sent while typing. Set MAPWALKER_PHOTON to a trusted Photon-compatible search endpoint to change providers. Selecting a match loads the map around its coordinates. Coordinate entry bypasses Photon. The default game font has limited support for non-Latin text.

## Carrying equipment

Flux starts unarmed. Look for gold weapon labels, move within 1.5 metres and press **F** to collect and equip a weapon. Press **1** for empty hands, **2** for the baseball bat or **3** for the machete. The highlighted option shows what Flux is carrying. Press **C** for a close-up. Left-click once per swing. Aim and weapon selection stay locked until recovery ends. Flux automatically swings low at a crawler in reach. Restarting or changing locations resets the selection.

Run `MapWalker --smoke bat` or `MapWalker --smoke machete` in separate empty directories to save a close-up of each item as `smoke.png`.

| Weapon | Damage | Standing reach | Crawler reach | Swing time |
| --- | ---: | ---: | ---: | ---: |
| Baseball bat | 65 | 1.73 m | 1.37 m | 0.88 s |
| Machete | 45 | 1.54 m | 1.24 m | 0.58 s |

The bat sweeps across the body and stuns for 0.55 seconds. The machete slashes down from above and stuns for 0.31 seconds. Each swing can hit one zombie at the halfway point. Run `MapWalker --preview-weapons` in an empty directory to capture both standing and low attacks at 30 fps.

## Flux's unarmed strikes

Aim at a target and left-click once per strike. Flux checks the closest object in reach in front of him. Targets up to 65 cm above his feet trigger a random left or right stomp. Taller targets and open space trigger a random left or right punch or high kick. Walk close to a stone on a pond bank in the offline district to try a stomp. Trees and building walls also count as targets. Use C for a close-up. Hold a movement key to resume moving when the strike ends. Flux keeps a fighting stance for ten seconds after the last punch or high kick, then lowers his hands. Moving temporarily blends out the stance. Stomps leave the timer unchanged. Nearby zombies in front take priority over scenery. Only zombies and Flux take damage.

Run `MapWalker --preview-guard` in an empty directory to capture the stance and timeout at 15 fps. Run `MapWalker --preview-strikes` in an empty directory for a 30 fps preview of the six moves in `strike000.png` through `strike191.png`.

## Surviving encounters

Clear ten levels on your chosen map. Each level starts with eight seconds to collect supplies. The lower left panel shows the level, zombies left, health and total kills. After the last kill, the next level starts three seconds later at your current location. Health and collected weapons carry over. Clear all 95 zombies to win. Press **R** after victory or defeat to start a new run.

Level 1 has five zombies. Each new level adds one zombie and increases movement speed by 5% of base speed. Upright zombies gain 10 HP and 2 damage per level, while crawlers gain 6 HP and 1 damage. Level 10 has 14 zombies moving at 145% of base speed.

Zombies spawn on open ground with a clear path to you, typically 8 to 14 metres away. In cramped areas they can appear closer. Zombies that lose contact for eight seconds can reappear nearby with their remaining health. They chase when they have a clear path within 14 metres. Hold Shift to sprint away or break contact behind a building. Red bars show nearby enemy health. A yellow bar fills as a zombie winds up. Standing zombies swipe, slam or bite. Crawlers rake with one arm or snap forward. Zombies switch moves on consecutive attempts. Move out of range or land a strike to interrupt it.

Confirmed hits spray blood in the direction of the blow. Droplets land on the terrain and clear after three seconds. A pool spreads beneath each fallen character. Zombie pools recede during the last second before the body disappears. Flux's pool stays until the encounter resets. Run `MapWalker --preview-blood` in an empty folder to capture two combat examples at 30 fps.

Flux rocks back from a frontal hit, pitches forward when hit from behind and doubles over when a crawler strikes. These reactions preserve your movement and attack timing. At zero health he falls onto his back before the defeat prompt appears. Press **R** to retry or **M** to choose a place. Run `MapWalker --preview-damage` in an empty directory to capture 165 frames at 30 fps.

Flux starts with 100 HP. On level 1, upright zombies have 80 HP and deal 15 damage. Punches deal 32 and high kicks deal 50. Level 1 crawlers have 50 HP and deal 10 damage. When unarmed, a left click automatically selects a 50-damage stomp against a nearby crawler. A hit requires a clear path and a target in reach at the moment of contact. Standing zombies recoil or stagger on impact. A killing blow knocks them backwards or drops them to their knees and then face down. Crawlers flinch or collapse in place. Fallen zombies no longer block movement or take hits. Bodies disappear after 7 to 13 seconds or when the wave ends. Defeated zombies stay out of the wave.

Press M to pause at the places menu. After defeat press R to restart in the current map section, or M to change locations. Choosing a new location resets health, kills and enemies. Run `MapWalker --check-battle` in an empty directory to capture an offline encounter.

## Health packs

Look for green crosses within 15 metres. Walk within 1.5 metres of a pack and press **F** to consume it. The prompt above the health bar shows how much HP you will regain. Flux uses the nearest reachable pack, up to 100 HP. At full health the pack stays on the ground.

| Pack | Restores |
| --- | ---: |
| Bandage roll | 10 HP |
| Field dressing | 20 HP |
| Medic pouch | 30 HP |
| First aid case | 40 HP |
| Trauma bag | 50 HP |

Every level replaces unused supplies with a fresh set of five single-use packs, a bat and a machete near Flux where space permits. Run `MapWalker --smoke packs` or `MapWalker --smoke level` in an empty directory to capture the supply models or level start in `smoke.png`.

## Continuous walking

Walk towards any edge to load the next 500 m section. Within 175 m of an edge, the game checks disk and prepares the neighbour in the background. Corners also trigger a diagonal request. The HUD shows your current coordinates. You can cross a loaded edge without respawning or reopening the menu. The offline district repeats without network requests.

The game keeps the current section and up to eight neighbours in memory. A single background worker fetches nearby sections, including elevation tiles where needed. A slow download can temporarily stop movement at the edge. You can still walk elsewhere. Failed requests retry after 15 seconds while you remain nearby, doubling the delay up to two minutes. Selecting another destination discards obsolete results. Cached files remain on disk until manually removed.

The grid uses a local projection anchored at the chosen latitude. For very long north/south journeys, scale accuracy gradually decreases. The existing polar and date-line restrictions still apply. Neighbouring downloads include a 20 m margin on each side to pick up features crossing the join. Shared terrain edges use matching elevations, but differences in map coverage can still affect buildings, trees and shorelines.

Run `MapWalker --smoke edge` for an offline screenshot across a section join. Run `MapWalker --check-stream 37.8024 -122.4187` to load the San Francisco preset and its eastern neighbour, compare the full shared edge and walk across and back. This test can download missing data. The local HTTP test covers retry and offline replay without contacting public providers.

## Map data

Selecting an uncached place sends a 500 m square bounding box, and walking near edges automatically sends nearby uncached bounding boxes to the [VK Maps Overpass service](https://maps.vk.com/osm/tools/overpass/) by default. Set MAPWALKER_OVERPASS to a trusted Overpass interpreter URL to change providers. Public servers may reject requests or be unavailable. See [server policies](https://wiki.openstreetmap.org/wiki/Overpass_API#Public_Overpass_API_instances) before wider deployment. Use a dedicated provider or your own instance for production.

The game keeps successful XML responses in maps/ under the working directory. Return to the same coordinates to play offline. New maps use the .v2.xml suffix. Older .xml maps still work offline but may lack building parts. To refresh a place, move both versions for those coordinates out of maps/ before selecting it. This cache reveals which coordinates you visited.

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), available under the Open Database License. The offline district is generated locally.

## Elevation and slopes

Select **San Francisco** to walk the Lombard Street switchbacks. The Windows build includes cached maps and elevation tiles for this area, its eastern neighbour and Paris. The fictional offline district stays flat.

For a real location the game checks maps/ for cached elevation tiles. Missing tiles are requested by geographic tile number from the [AWS Terrain Tiles dataset](https://registry.opendata.aws/terrain-tiles/) using the [Terrarium PNG encoding](https://github.com/tilezen/joerd/blob/master/docs/formats.md). This reveals the general location to the tile provider even if the street map was already cached. Set MAPWALKER_TERRARIUM to `offline` for cached elevation only, or set it to another trusted Terrarium base URL. A missing tile can add up to six seconds per request. If coverage is incomplete, the game identifies the flat fallback in the HUD.

Elevation is approximate. The game interpolates source pixels onto a 10 m grid with no vertical exaggeration. The terrain, player, roads and parks use the same triangle heights. Movement speed follows distance along the slope. Building floors stay horizontal and foundations extend downhill. Water surfaces use the average shoreline elevation with a transition around the banks. The reflection pass uses one visible water level per frame. Steep slopes, retaining walls and individual steps may differ from the real street.

Elevation credits are listed in [Mapzen terrain attributions](https://github.com/tilezen/joerd/blob/master/docs/attribution.md). US terrain uses USGS 3DEP, with global GMTED2010 and SRTM courtesy of the U.S. Geological Survey. European terrain uses EU-DEM layers produced using Copernicus data and information funded by the European Union. UK terrain data � Environment Agency copyright and/or database right 2015. All rights reserved.

## Building generation

Choose **Paris** and zoom out to see the cathedral and its individual roof sections. The local Paris sample combines the original streets and outlines with a separate OpenStreetMap building-part extract. Its entrance and relation queries timed out. New downloads request both. After a gateway error the lighter query retains building parts but omits entrances and relations.

The importer in architecture.cpp reads [OpenStreetMap Simple 3D Buildings](https://wiki.openstreetmap.org/wiki/Simple_3D_Buildings). It joins multipolygon rings, cuts courtyard holes from roofs and collision geometry, and retains elevated parts. Ground parts covering at least 85% of an outline on a sample grid replace it. Incomplete or overlapping data can leave duplicate surfaces or gaps. A 2.4 m clearance allows walking beneath elevated sections.

Tagged height takes priority over estimates from floor counts and roof levels. The generator uses roof shape, height, angle, orientation and direction where supported. Flat, gabled, skillion, hipped, pyramidal, gambrel, mansard, cone and dome forms are approximations. Irregular footprints may have simplified ridges. Mapped colours tint the surface and material tags select its texture. Mapped entrance nodes position doors when they coincide with an outline vertex.

Missing information comes from building use, a Paris-specific style, and stable variations based on the OSM identifier. Window spacing, door styling, arches and trim are generated. Fine trim is hidden at wider zoom. These are stylised meshes without photographic textures or external landmark models. The game does not yet model interiors, coastlines or bridge crossings.

Run `MapWalker --fetch 48.853 2.3499` to see counts of rendered sections, tagged roof shapes, explicit heights, courtyard holes and entrance matches for a location.

## Materials and sunlight

The desktop GLSL 3.30 shaders in lighting.cpp generate stone, brick, plaster, timber, concrete, slate, terracotta, standing-seam metal and glass finishes in metres. Material selection uses mapped tags when available and architectural defaults elsewhere. These are generated textures, so the game needs no imagery downloads.

Sunlight has a manually adjustable compass direction and fixed elevation. It does not use the local clock. A 3072 by 3072 filtered depth map captures building shells, trees and the player. Hidden building sections continue casting shadows when the camera cuts them away. Window and trim panels receive light but do not cast individual shadows. Shadow detail decreases as the camera zooms out. If shader or depth target initialisation fails, the game logs a warning and uses unlit colours.

## Landscape

Choose **Offline district** and walk northeast from the starting crossroads to find a garden pond. Ground shading distinguishes paving stones, gravel paths, asphalt, grass and soil. Recognised OpenStreetMap road surface tags override the road defaults.

Full downloads request individual trees, woodlands and grass areas. Older caches and lighter retries may lack this information. Mapped tree positions, heights and needle-leaf tags take priority. The game fills sparsely mapped green areas with repeatable tree placements that avoid roads, buildings and water. Mapped and generated trunks block movement. The player can walk under the canopy. A short stump marks the collision point when leaves would obscure the player.

Visible water uses a half-resolution mirrored view of nearby geometry, animated ripples and sun highlights. Rocks and grass decorate park shorelines. Water boundaries still use the map polygons for collision. Large rivers and lakes represented only by multipolygon relations are not imported yet.

Run `MapWalker --smoke pond` for a hidden offline garden screenshot or `MapWalker --check-water` for a GPU reflection and animation check.

## Build and check

Install raylib 6, libcurl, libpng, Boost.PropertyTree headers and pugixml. Use CMake 3.20+ and a C++17 compiler. On this Windows machine the Release build uses these PowerShell commands from the project root.

```powershell
cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=E:/Development/Libraries/vcpkg/scripts/buildsystems/vcpkg.cmake -DCMAKE_PREFIX_PATH=E:/Development/Libraries/raylib-6.0_win64_msvc16
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
python test_download.py build/Release/MapWalker.exe
.\build\Release\MapWalker.exe
```

On other desktops with the CMake packages installed use `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and `cmake --build build`. Only Windows x64 has been tested. Python is optional and runs the local HTTP and cache test. Use `--smoke` for a hidden graphics check that writes smoke.png, or `--fetch 51.5115 -0.128` to fetch or read a cached location without opening a window.



Run `MapWalker --check-layers` with a graphics context available to check road and footpath pixels across 24 camera positions, angles and zoom settings. For visual inspection, `MapWalker --smoke 48.853 2.3499 0.58 115` captures Paris with yaw in radians and an orthographic view height in metres.

Run `MapWalker --check-lighting` to verify opposing sunlight directions, shadow contrast and a textured stone wall on the GPU. An optional final argument to `--smoke` sets the sun angle in radians. For example, `MapWalker --smoke 48.853 2.3499 -1.05 180 -2.15` shows a wide view of the cathedral.

## Editing Flux

Flux walks at 1.8 m/s and runs at 5.6 m/s with Shift held. The game adjusts foot placement to the local slope and drives four spring sections per coat tail from the stride and turn rate. For a repeatable visual check, run `MapWalker --preview-gait` in an empty output directory. It writes 165 frames named `gait000.png` through `gait164.png` at 30 frames per second, including a turn and stop.

Open `assets/Flux.blend` and press Space to preview the basic joint rig. Edit the meshes and viewport material colours, keeping each mesh parented to its original joint. Apply modifiers before exporting. The game drives its own walk and run cycles in `character.cpp`.

Save the scene and run these commands from the project directory with Blender on PATH.

```sh
blender --background assets/Flux.blend --python-exit-code 1 --python assets/export_flux.py
cmake --build build --config Release
```

The game embeds the generated mesh. Players don't need Blender. Run `MapWalker --smoke flux` for an offline preview in `smoke.png`. The separate generator `assets/flux.py` recreates the original scene and overwrites both the Blender file and the mesh.

## Zombie library

Open `ZombieGallery.cmd` beside the Windows executable or run `MapWalker --zombies`. Use **1**, **2** and **3** for Walk, Run and Crawl. Preview standing attacks with **4** Swipe, **5** Slam and **6** Bite. Use **7** Rake and **8** Snap for crawling attacks. Press **Tab** to switch to reactions. Use **1** Recoil, **2** Stagger and **3** Flinch for hits, or **4** Fall, **5** Buckle and **6** Collapse for deaths. Hold **Q/E** to rotate, **Space** to pause and **Esc** to leave. The gallery runs separately from the live map.

| Character | Walk | Run | Crawl |
| --- | --- | --- | --- |
| Shiver | Limp with a dragging left foot | Uneven charge | Short left pull |
| Haze | Hunched, restless steps | Quick alternating reaches | High, fast scramble |
| Chime | Stiff shuffle with arms extended | Short, rigid strides | Low two-handed pull |
| Shroud | Lurching stride | Lunging sprint | Long alternating reaches |
| Murk | Heavy shoulder sway | Stomping charge | Wide, swaying crawl |

Each file in `assets/zombies` pairs an editable Blender rig with a GLB containing three movement loops, five attacks, three hit reactions and three deaths. Each attack lasts one second, with contact at frame 14 of 30. Open a Blender file, select the armature and choose an action in the Dope Sheet's Action Editor. The timeline starts at zero and defaults to the Walk length. Set the end frame to the last key of the selected action to preview the whole loop. Export all actions with vertex colours at 30 fps. Running `blender --background --factory-startup --python-exit-code 1 --python assets/zombies.py` regenerates and overwrites all five pairs. Rebuild to copy the GLBs beside the executable.

The game uses one `Zombie` per independently posed instance with an active graphics context. Call `load` once with the kind and a compatible shader, `pose` with the motion and elapsed seconds, and `draw` with a position and heading in degrees. The caller controls translation. Keep the shader alive until the instances are destroyed.

Run `python assets/test_zombies.py` to verify all 70 exported clips. With a graphics context, `MapWalker --check-zombies` renders one PNG per mode. `MapWalker --preview-zombies` writes 672 numbered PNGs at 24 fps. Use `MapWalker --preview-reactions` for just the 288 hit and death frames. Run these commands in an empty output directory.

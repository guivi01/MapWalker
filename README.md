# MapWalker

A C++17 walking prototype with overhead and first-person cameras. Start MapWalker and choose **Offline district** for a fictional neighbourhood, select a city preset, or paste decimal latitude and longitude such as `51.5115, -0.128` and press Enter. You can also type or paste a place, landmark, postcode or street address. Press Enter to search, then click one of up to four matches or use Up/Down and Enter. Clear resets the field.

In the default overhead view, your character faces the mouse cursor while you move independently. **W** moves up the screen, **A** left, **S** down and **D** right, even when you rotate the camera. Hold **Shift** to run. **Left-click** to attack. The green dot turns red over a zombie, even outside attack range.

Press **V** during play to switch to first person. Move the mouse to turn and look up or down. **W/S** move forward and back, **A/D** strafe, and **Shift** runs. Aim with the centre crosshair and left-click to attack. You can move while firing. **F** collects supplies and **1–9** select weapons. **Esc** or **M** opens the menu and releases the mouse. Press **V** again to restore the previous overhead angle and zoom.

In overhead view, rotate with Q/E and zoom with the wheel. Press C to toggle a close-up of Flux. Use Q/E to see the outfit from different angles. The 24-hour clock above the radar starts at 09:00. One real second advances one game minute during active play. Tap `[` to rewind 15 minutes or `]` to advance 15 minutes. Hold either key to move three game hours per second after a short delay. The clock pauses in the menu, while the game is unfocused and after victory or defeat. Changing the time affects lighting and leaves combat speed unchanged. Press M to open the menu and Escape to toggle it. Close the window to quit. Closing the game waits for pending requests. A map request can take 40 seconds, plus one lighter retry after HTTP 502 or 504.

## Choose a character

Open **Character** at the top of the places menu, either at startup or by pressing **M** during play. Click a portrait or use the arrow keys. Hold **Q/E** to turn the preview and press **Space** to toggle walking. Click **Select** or press **Enter** to confirm. **Esc** cancels. Resume the game or choose a location.

Flux is the default. Cinder, Vex, Quartz, Zephyr, Onyx, Ember, Sable, Drift, Summit, Helix, Glint, Slate, Prism, Flint and Volt share the same movement, combat and health rules. Switching preserves your current gear, health and progress. Your character stays selected across restarts and location changes until you close the game.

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

Collect a gold-labelled weapon with **F**. Use its number key to re-equip it. Aim with the cursor or first-person crosshair. Hold the left mouse button for automatic fire with the Lewis gun or M249 Minimi, or click once for a single shot. Other guns fire once per click. Ammo is unlimited. You keep collected weapons between waves until you restart or change locations.

| Key | Weapon | Damage | Range | Time per shot |
| --- | --- | ---: | ---: | ---: |
| **4** | Pistol | 45 | 30 m | 0.36 s |
| **5** | Shotgun | 40–100 | 12 m | 0.87 s |
| **6** | BB gun | 16 | 18 m | 0.16 s |
| **7** | Grenade launcher | 67–135 | 27 m | 1.35 s |
| **8** | Lewis gun | 32 | 36 m | 0.15 s |
| **9** | M249 Minimi | 24 | 38 m | 0.10 s |

Pistol, Lewis gun, M249 and BB shots stop at the first zombie in their path. The shotgun hits a cone of zombies and deals more damage up close. Hits register when the gun fires, with short streaks showing the path of the shot. Grenades follow a gravity-driven arc toward the clicked spot and explode on arrival, about 0.4–1.13 seconds after launch depending on distance. They damage zombies within 3.4 metres, with the strongest effect at the centre. Cover blocks shots and blast damage.

Run `MapWalker --smoke firstperson` in an empty directory to check crosshair targeting and capture the M249, fists, bat and machete at eye level. Run `MapWalker --smoke guns` in an empty directory to capture the six models in `gun4.png` through `gun9.png`. Run `MapWalker --smoke minimi` to capture two bursts and recovery at 60 fps in `minimi000.png` through `minimi149.png`. Use `MapWalker --smoke projectiles` to capture a 60 fps sequence of pistol, shotgun and grenade fire in `projectile000.png` through `projectile215.png`.

## Flux's unarmed strikes

Aim at a target and left-click once per strike. Flux checks the closest object in reach in front of him. Targets up to 65 cm above his feet trigger a random left or right stomp. Taller targets and open space trigger a random left or right punch or high kick. Walk close to a stone on a pond bank in the offline district to try a stomp. Trees and building walls also count as targets. Use C for a close-up. Hold a movement key to resume moving when the strike ends. Flux keeps a fighting stance for ten seconds after the last punch or high kick, then lowers his hands. Moving temporarily blends out the stance. Stomps leave the timer unchanged. Nearby zombies in front take priority over scenery. Only zombies and Flux take damage.

Run `MapWalker --preview-guard` in an empty directory to capture the stance and timeout at 15 fps. Run `MapWalker --preview-strikes` in an empty directory for a 30 fps preview of the six moves in `strike000.png` through `strike191.png`.

## Surviving encounters

Clear ten levels on your chosen map. Each level starts with eight seconds to collect supplies. The lower left panel shows the level, zombies left, health and total kills. After the last kill, the next level starts three seconds later at your current location. Health and collected weapons carry over. Clear all 95 zombies to win. Press **R** after victory or defeat to start a new run.

Level 1 has five zombies. Each new level adds one zombie and increases movement speed by 5% of base speed. Upright zombies gain 10 HP and 2 damage per level, while crawlers gain 6 HP and 1 damage. Level 10 has 14 zombies moving at 145% of base speed.

Zombies spread out across nearby streets and open ground, typically 16 to 53 metres away. Cramped areas can bring them closer. Roamers spot you within 14 metres, patrols within 11 metres and guards near supplies within 8 metres. All need a clear line of sight to start chasing. Losing sight of you lets them resume their routines. If you walk over 115 metres away they can relocate to the new area with their remaining health.

The radar rotates with the camera. Gold squares mark weapons, green crosses show health packs and red dots mark zombies. A ring around a zombie means it is chasing you. The radar covers 55 metres and keeps distant enemies on its rim. Run `MapWalker --smoke patrol` for an overview of a live wave.

Hold Shift to sprint away or break contact behind a building. Red bars show nearby enemy health. A yellow bar fills as a zombie winds up. Standing zombies swipe, slam or bite. Crawlers rake with one arm or snap forward. Zombies switch moves on consecutive attempts. Move out of range or land a strike to interrupt it.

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

Every level reshuffles the five single-use packs and eight weapons. Look for one weapon within 5 to 9 metres of the level start. The remaining weapons and health packs are scattered up to 45 metres away, sometimes around corners. Tight spaces can bring supplies closer together. Run `MapWalker --smoke packs` or `MapWalker --smoke level` in an empty directory to capture the supply models or level start in `smoke.png`.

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

Press **F8** for image credits. Street photographs and rectified textures are [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) from KartaView contributors under the [KartaView terms](https://kartaview.org/terms). Retain attribution and share-alike licensing when sharing adapted imagery.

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

The game clock drives the light direction, elevation and colour. Dawn and dusk fall around 06:00 and 18:00 in every location. Moonlight, cool shadows and scattered warm windows keep night scenes visible. Run `MapWalker --smoke night` to preview the radar and lighting at 22:00. A 3072 by 3072 filtered depth map captures building shells, trees and the player. Hidden building sections continue casting shadows when the camera cuts them away. Window and trim panels receive light but do not cast individual shadows. Shadow detail decreases as the camera zooms out. If shader or depth target initialisation fails, the game logs a warning and uses a screen tint for nightfall.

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

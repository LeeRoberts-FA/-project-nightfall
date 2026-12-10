# Project Nightfall — Blackwater Signal

Blackwater Signal is the native Unreal Engine 5.8 development project. Its first expedition spans Quarantine Row, the East Floodworks, and Signal Railway across a 270 m × 146 m district. Survey the triage station, flood pump, and signal tower in any order. Recover optional supplies and extract after all three records are secured.

The project uses Unreal character movement, Enhanced Input, a shoulder camera, and a listen server. The host owns survey progress, loot, damage, patrols, and respawns. The host checkpoint survives a game restart. Party progress is shared with clients during a session. The checkpoint format stores mission progress, with player position and inventory reset at the safe spawn after a restart.

`Content/Data/BlackwaterChunks.json` is the expandable map/DLC and province/world manifest. Its map entries identify playable map packages; DLC entries provide stable content IDs, separate map and chunk package roots, and the maps they can extend. Each province record associates one map with explicit XY boundaries, biome regions and tags, spawn clusters, and initial/DLC-gated availability. Adding a province means registering a map and its matching province record; the loader rejects missing or duplicate map ownership, invalid bounds, unknown DLC requirements, and spawn points or biomes outside the world. Each chunk references its map and, when optional, a DLC ID instead of a boolean flag. `FBlackwaterData::Load` validates catalog references, package roots, exclusive X-axis ownership, and that every site, cache, extraction, and patrol belongs to exactly one chunk at its authored location. `ABlackwaterWorld` unions `ChunksToActivate` candidates for every replicated player character and hostile, so split co-op players and moving patrol AI both retain their surrounding chunks. It builds at most one newly needed chunk per world tick and immediately unloads chunks outside the current interest set, spreading multi-chunk transitions across ticks while preserving active chunks. Chunk-owned mesh batches, lights, and signs are destroyed when no player or hostile needs that chunk; shared boundary/road geometry and global lighting remain persistent. A neighboring available chunk is built within the configured preload distance, and ownership-aware transitions only build or unload chunks when the active set changes. This is procedural component streaming: source meshes/materials stay cached on the world actor, and the manifest's `levelPackage` entries are not yet loaded as authored Unreal sublevels. The included Blackwater: Aftershock entry remains an optional expansion registration and is not installed by default.

## Open and build

Install Unreal Engine 5.8 and its platform C++ toolchain. Use Python 3.11 or later. A staged art pack supplies the FBX, texture, animation, and audio input files. Building the pack from the repository uses Blender, Node.js, and Pillow.

From the repository root on Windows, run the commands below with the matching Unreal Engine path. On Linux use the installed engine path, a supported toolchain, and `python3`.

```powershell
python native/Tools/BuildNightfall.py prepare --engine "C:\Program Files\Epic Games\UE_5.8" --art-inputs "C:\path\to\Blackwater-Unreal-Art-Pack"
python native/Tools/BuildNightfall.py play --engine "C:\Program Files\Epic Games\UE_5.8"
```

The prepare command builds the Editor module, imports the checked art, creates the Blackwater level, and runs the native Unreal automation tests. The Editor import is verified through its log and tests have a JSON report. After preparation, open `native/ProjectNightfall.uproject` and use Play in Editor, or build a standalone executable.

```powershell
python native/Tools/BuildNightfall.py package --engine "C:\Program Files\Epic Games\UE_5.8"
```

To recreate the art pack, run `python native/Tools/BuildNightfall.py art` with Blender and Node.js on PATH and Pillow installed. The existing Nightfall asset script verifies the source assets before conversion. The build creates the files below `native/Saved/BuildInputs`. The importer fills missing assets in `/Game/Nightfall` and reuses previously authored assets.

## Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Move and look | WASD and mouse | Left and right sticks |
| Jump | Space | Cross or A |
| Sprint | Left Shift | Left stick click |
| Focus and pulse | Right and left mouse buttons | Left and right triggers |
| Select Assault, Medic, Heavy, Scout | F1, F2, F3, F4 | D-pad up, right, down, left |
| Class ability | Q | Circle or B |
| Recharge | R | Square or X away from an interaction target |
| Survey, recover, extract | E | Square or X near a target |
| Swap shoulders | V | R1 or right bumper |

The server selects the Square action using the operative's position and expedition state. An obstructed interaction still takes precedence over recharging.

## Operative roles

Role selection is server-authoritative and replicates to the squad. Assault has 120 maximum health and a five-shot pulse fan that consumes five cells. Medic has 115 health and heals injured friendly operatives within 6 m by up to 65 health. Heavy has 165 health, moves and fires more slowly, and restores up to 50 of its own health. Scout has 100 health, moves faster, and dashes in its aim direction. Each successful class ability has a 16-second cooldown; the HUD reports readiness.

The native game reads local controller tuning from the `[/Script/NightfallNative.NightfallCharacter]` section in `Game.ini`:

| Setting | Default |
| --- | --- |
| `GamepadMoveDeadZone` | 0.12 |
| `GamepadLookDeadZone` | 0.12 |
| `GamepadLookSensitivity` | 1.0 |
| `GamepadAimSensitivity` | 0.65 |
| `bInvertGamepadY` | false |

Melee on R3, evade/crouch on Circle, weapon swap on Triangle, abilities or tools, quick slots, map, and menu actions remain deferred until the corresponding native mechanics are available. The Tactical preset, per-action remapping, and vibration controls also remain pending. Validate USB DualSense bindings, controller reconnect, and window focus in a running Unreal build.

## Co-op and difficulty

Launch one machine with `play --host` and the other with `play --join 192.168.1.10:7777`, using the host's LAN address. For two local sessions, use `--join 127.0.0.1:7777`. Each machine needs the same prepared build. Select Recruit, Veteran, or Nightmare with `--threat`. Use `--fresh` to test a clean expedition without reading or overwriting the host checkpoint.

## Graphics

The district uses Lumen lighting and reflections, Nanite on selected landmark meshes, Virtual Shadow Maps, and volumetric fog. Balanced and Cinematic use the software Lumen path. The optional `--graphics rtx` launch mode checks for a visible NVIDIA RTX GPU on Windows before requesting hardware Lumen with DirectX 12. Add `--trace` to record CPU, GPU, frame, and networking events in Unreal Insights. Compare the same route and camera between profiles. [Lumen technical details](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine) · [Unreal Insights reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-insights-reference-in-unreal-engine-5).


On an RTX Windows workstation, add the official NVIDIA Unreal 5.8 plugin archive during `prepare` to build the optional DLSS route.

```powershell
python native/Tools/BuildNightfall.py prepare --engine "C:\Program Files\Epic Games\UE_5.8" --art-inputs "C:\path\to\Blackwater-Unreal-Art-Pack" --dlss-archive "C:\path\to\UE5.8-DLSS.zip"
python native/Tools/BuildNightfall.py play --engine "C:\Program Files\Epic Games\UE_5.8" --graphics rtx --dlss --trace
```

The staging tool checks the vendor descriptors and extracts only DLSS and its Streamline NGX dependency outside Git. The runtime uses NVIDIA's support query and the Quality mode's recommended screen percentage, with the standard Unreal upscaler as the fallback if the feature is unavailable. Check the session log and trace to confirm activation on the target PC. [Official NVIDIA Unreal plugin](https://developer.nvidia.com/rtx/dlss).

## Validation

```bash
g++ -std=c++20 -Wall -Wextra -Werror -I native/Source/NightfallNative/Public native/Tests/ReconRulesTest.cpp -o /tmp/nightfall-recon
/tmp/nightfall-recon
g++ -std=c++20 -Wall -Wextra -Werror -I native/Source/NightfallNative/Public native/Tests/ChunkActivationRulesTest.cpp -o /tmp/nightfall-chunks
/tmp/nightfall-chunks
python3 -m unittest discover -s native/Tests -v
```

The portable tests cover all survey orders, party reward deduplication, extraction locking, checkpoint consistency, difficulty, chunk activation transitions, map bounds, and the project manifest. When generated art is present, they also verify the FBX, PNG, WAV, and SHA-256 inputs. The Unreal automation tests load the cooked project assets and confirm the operative, infected, and motion assets use the same skeleton.

Blender renders from `Tools/PreviewAssets.py` are art previews of the exported kit. Use the native build to verify animation and weapon alignment, lighting on the target GPU, and multiplayer movement, recovery, and extraction across two actual clients. See the repository [art and motion credits](../ASSET_CREDITS.md).

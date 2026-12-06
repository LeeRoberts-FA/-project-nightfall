# Blackwater Signal qualification

This record qualifies the source and staged inputs for the first Blackwater district at `647eda3bb5ea5170f6eed4455bbaa40c467b5ae5`. [Issue #30 and the owner directives](https://github.com/LeeRoberts-FA/-project-nightfall/issues/30) govern the native slice. Keep future regions behind the district acceptance gates below.

## Measured district and staged inputs

`Content/Data/Blackwater.json` describes a 270 m × 146 m (3.942 ha) district, split into Quarantine Row, East Floodworks, and Signal Railway. It declares three survey sites, two supply caches, one extraction pad, and seven patrol placements. The host spawns a difficulty-dependent subset of the patrols. These are source measurements.

The HP's staged `Saved/BuildInputs/manifest.json` has schema 1 and SHA-256 `5704f5061497e7ae8656759f1753d3331fac7d16ebf3cc2c6c3a596e8d2527a9`. All 34 payloads matched their manifest hashes. Sizes exclude the 3,661-byte manifest.

| Input type | Count | Bytes | MiB |
| --- | ---: | ---: | ---: |
| Static kit FBX | 12 | 4,154,944 | 3.962 |
| Skeletal mesh FBX | 2 | 1,777,848 | 1.695 |
| Animation FBX | 10 | 6,733,704 | 6.422 |
| Material PNG | 9 | 43,029,356 | 41.036 |
| Pulse WAV | 1 | 29,804 | 0.028 |
| **Total** | **34** | **55,725,656** | **53.144** |

Each material surface has a color, normal, and roughness input. The color and normal inputs are 2048 × 2048 for asphalt and concrete and 2048 × 1024 for brick. Roughness inputs use half those dimensions on each axis. The pulse input is mono, 48 kHz, 16-bit, and 0.310 seconds. Source bytes are evidence for staging. Capture cooked bytes, streaming memory and GPU cost on the build host. Preserve the [asset credits](../../ASSET_CREDITS.md) and verify the recipe and hashes through `BuildNightfall.py prepare --art-inputs` on that host.

## World and persistence boundary

1. Keep Blackwater's current bounds and expedition order. `ImportUnrealAssets.py` creates a partitioned map when the map asset is absent. `ABlackwaterWorld::Build` currently generates the whole district at runtime into one non-replicated world actor with batched static mesh components. The map setting alone does not partition those generated components.
2. First extract a **visual-only** seam within East Floodworks. Author one group of existing distant yard props as spatially loaded actors in the partitioned map, reusing the verified kit. Suppress just the matching runtime props when the authored group is present. Keep ground, roads, live collision, lights that affect play, patrols, and survey and extraction points on the existing path during this experiment. Use standard World Partition streaming sources and record a visible load and unload on the same route. Add an HLOD layer only after the baseline trace identifies a benefit. [World Partition Data Layers](https://dev.epicgames.com/documentation/unreal-engine/world-partition-data-layers-in-unreal-engine) · [World Partition HLOD](https://dev.epicgames.com/documentation/unreal-engine/world-partition-hierarchical-level-of-detail-in-unreal-engine)
3. Keep mission state in `ANightfallGameState` and its host checkpoint. Runtime-loaded visual content must never award rewards, change extraction state, respawn loot, or decide if an interaction is in range. Preserve the current behavior when a client leaves or rejoins the district. Verify replicated progress and duplicate-reward rejection while players stand in different cells.
4. Keep the schema 1 manifest and save format for the visual seam. Save slot `Nightfall_Blackwater_v1` stores the three survey bits, two supply bits, and completion, with positions and inventory reset at the safe spawn. These bit positions depend on array order, so preserve existing order and IDs. Before another region changes progress semantics, define separate content and save versions and region-scoped stable site IDs. Migrate the v1 bits explicitly in the fixed order `triage`, `pump`, `relay` and `med-locker`, `rail-locker`. Test completed, partial, corrupt, and unknown-version fixtures. Keep the prior slot until a migrated save has been written and reloaded successfully.

## Draft budgets for the first district

These are proposed gates for owner review. Use the same prepared Development build, 1920 × 1080 resolution, effective screen percentage, graphics profile, district route and camera in every comparison. Begin with Balanced on a qualified AMD or NVIDIA workstation. Profile hardware Lumen or DLSS separately on a compatible, verified Windows RTX workstation. [Unreal Insights 5.8](https://dev.epicgames.com/documentation/unreal-engine/unreal-insights-reference-in-unreal-engine-5?lang=en-US)

| Budget | Initial target and measurement |
| --- | --- |
| Frame time after warm-up | p95 ≤ 16.7 ms, p99 ≤ 33.3 ms and at most one frame over 50 ms in a 120-second route. Report game, render and GPU timings from the trace. |
| Cold load and streaming | ≤ 30 s from native client launch to controllable spawn on an SSD. For the proposed seam, report p95 load-to-ready over 10 crossings in both directions and require ≤ 1 s from the prefetch boundary. Confirm props are ready before they enter the camera or affect play. |
| Live memory | ≤ 4 GiB peak client resident memory and ≤ 3 GiB peak project GPU allocation on a workstation with 8 GiB or more graphics memory. Report peak during traversal and for host/client with each host process measured separately. |
| Asset staging | ≤ 64 MiB of checked source payloads for this district. Keep new environment color and normal inputs at ≤ 2048 px on the longest edge and roughness at ≤ 1024 px unless a captured comparison supports an exception. |
| Cooked content | ≤ 256 MiB for `/Game/Nightfall` content in the staged package, excluding engine, binaries, shaders shared with the engine and debug artifacts. Record the method and package SHA so the budget can be compared consistently. |
| Build workspace | Keep at least 50 GiB free on the HP model partition. Keep generated art and traces under `/var/lib/lxrion/models/development/nightfall` while retaining `/var/lib/lxrion/projects/nightfall` as the canonical checkout. |

## Build and gameplay evidence

| Gate | Status at this baseline |
| --- | --- |
| Supported host | Pending. The HP is Alpine 3.24.4 with musl 1.2.6 and has no Unreal build tools in the inspected paths. Its integrated AMD Radeon enumerates with RADV/Mesa 26.1.6. The Windows Gateway has no verified UE 5.8 installation, 14.9 GiB RAM and Vega 10 reporting 1 GiB graphics memory. Identify an existing Windows x64 UE 5.8 host with the required compiler, or an existing glibc Ubuntu 22.04/Rocky Linux 8 UE host and v26 toolchain. [Epic Windows requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/hardware-and-software-specifications-for-unreal-engine?application_version=5.8) · [Epic Linux requirements](https://dev.epicgames.com/documentation/unreal-engine/linux-development-requirements-for-unreal-engine?lang=en-US) |
| Art staging | Passed file hashes for the 34 inputs above. Editor import, cooked asset loading and visual inspection are pending. |
| Controller device layer | The owner recorded 4,036 noninitial input events covering 10 buttons and all eight reported axes on the HP. Native actions, focus/reconnect behavior and haptics require gameplay testing. [Physical input record](https://github.com/LeeRoberts-FA/-project-nightfall/issues/30#issuecomment-7452356147) |
| Engine, play, networking and performance | Pending until an existing UE 5.8 host is available. Attach actual build, import, automation, play and trace receipts. |

On a qualified host, complete the following in the same isolated checkout and save evidence with its exact commit, art manifest hash, engine version, OS, GPU, driver and graphics settings.

1. Use `BuildNightfall.py prepare --engine <path> --art-inputs <verified-pack>` for the Editor compile, import log (`NIGHTFALL_EDITOR_IMPORT_READY` in `Saved/Logs/BlackwaterImport.log`) and failure-free `Nightfall` automation report (`Saved/Automation/index.json`). Then use `package` to produce a Development client for the tested platform.
2. Play solo from Quarantine Row through East Floodworks and Signal Railway to the pad. Record the actual view of the operative and infected rigs, aim, reload, locomotion transitions, weapon attachment, hit feedback and camera clearance. Survey all three sites and exercise rewards, checkpoint restart and extraction. Verify the supported DualSense and keyboard/mouse actions, including release and fresh press following focus loss and reconnect.
3. Run the same prepared build on two physical devices using native `--host` and `--join`. Confirm shared survey progress, one award per site/cache, extraction gating, respawn, and disconnect/rejoin without a duplicate reward. Capture host and client results and describe the network conditions used.
4. Capture a cold load and three warm runs of the same 120-second route with `play --graphics balanced --trace`. Include `Saved/Profiling` trace files, frame and memory measurements, and staged bytes. For the streaming experiment compare the same route before and after the change, record cell load and unload, and check for missing assets, collisions or state at the boundary. Expand past Blackwater only after the owner has reviewed those results.

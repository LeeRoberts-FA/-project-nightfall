# Project Nightfall — open-world online RPG architecture

## Confirmed owner requirements
- Male main protagonist. Original name and biography remain unresolved; do not replace prior canon.
- Open-world exploration and RPG freedom inspired by Skyrim/Morrowind, with online multiplayer.
- Owner ambition: pursue record-breaking explorable world scale, with continuous expansion rather than arena-only or point-and-click play. See [WORLD_SCALE_STRATEGY.md](WORLD_SCALE_STRATEGY.md). Record status, map size and release targets are unverified until measured.
- PlayStation is a priority alongside PC and other feasible platforms; expandable maps, equipment and DLC.
- Maintain Nightfall's own intellectual property; do not copy protected Elder Scrolls assets, maps, names, lore or code.

## Proposed player experience (not final story canon)
Explore a continuous region with roads, settlements, wilderness, interiors, ruins and hostile zones. Players may follow the main story or discover optional quests, factions, vendors, equipment, crafting and secrets. Existing Titan Raid and Blackwater Outbreak can become repeatable instanced operations accessed from the world. Canonical protagonist anchors the narrative; individual multiplayer avatar identity/customization is a separate design question. Solo exploration and small-group co-op are the first target, with larger shared zones evaluated after profiling. No player count or map size is promised.

## Domain boundaries
- World content: stable region/cell/POI IDs, adjacency, collision, nav data, spawn tables, quest references and asset manifests; independent from rendering and hosting.
- World streaming: load nearby cells asynchronously, budget resources and use LOD; clients render only authorized relevant state. Art assets and authoritative simulation data are separately versioned.
- World session: authoritative simulation, spatial interest management, validated movement, enemies, interactables, region transition; no global broadcast of all entities. Initially one bounded region per server; future region handoff requires validated session transfer and explicit failure recovery.
- Quest state: versioned objective graph and server-validated transitions; distinguish personal, party and world scopes. Persist rewards idempotently so reconnects do not duplicate loot.
- Player persistence: account ID separate from character ID and platform identity; inventory, skills, quest checkpoints and safe spawn location stored durably with migration, audit and rollback.
- Instanced operations: bounded mission server lifecycle, party entry/exit, difficulty, results and idempotent reward transfer. Existing browser game remains a baseline, not an MMO backend.
- Content releases: immutable IDs, schema version, pack dependencies, asset provenance and entitlement checks. New zones must not corrupt base-game saves; pin compatible versions during a session and provide migration and rollback.
- Platform adapters: input, local storage, identity, invites, entitlements and packaging; no platform SDK files in public repository.

## Implementation sequence
1. Preserve working browser game and isolate current game rules from hardcoded content. Introduce gamepad support and versioned catalog with compatibility tests.
2. Build a small explorable district prototype, with a safe hub, adjacent hostile area, one indoor location, a quest chain, and entry into an existing raid. Test boundaries, movement, save/reconnect and reward idempotency. Existing arena geometry is not assumed to be reusable as a complete open world.
3. Prototype a native PC client with region streaming, controller navigation, authoritative network state and equivalent content; compare engine/hosting options against actual hardware constraints.
4. Add persistent profiles and cooperative exploration. Benchmark concurrent players, bandwidth, server tick, memory, interest management and cell transitions before expanding shared-world population.
5. Pursue PlayStation approval, licensed tools and native port; add further regions/DLC only after content pipeline and save migrations are proven.

## Acceptance gates
- Existing combat/network/browser regressions remain green.
- New world content rejects broken references and incompatible schema versions.
- Cell boundary crossings and reconnects preserve validated player position and progression; no duplicate rewards.
- Server owns movement, combat, quest state and inventory; clients cannot grant themselves rewards or unlock paid content.
- Asset loading does not block simulation; profile frame times on low-spec and target hardware. Profile server loads before promising scale.
- No paid service, platform access, large hosting capacity or engine migration assumed. Physical PlayStation testing and certification require authorized access.

Status: design proposal only; no runtime or deployment changes in this document.

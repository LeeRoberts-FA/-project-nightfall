# Nightfall — world scale strategy
Date: 2026-12-01

## Owner direction
Pursue an exceptionally large, continually expandable online open world, with direct movement and real-time combat, not an arena-only game or point-and-click movement. The main protagonist is male. Preserve established character canon when recovered. PlayStation is a priority; PC and other platforms remain targets subject to feasibility and approval.

## Define what counts
A record claim must compare the same metric: released, actually traversable terrain area in square kilometers, with player-controlled traversal and a reproducible measurement procedure. Track generated address space, released traversable land, accessible interiors, authored content density and active player capacity separately. Exclude inaccessible cells, repeated shards and unloaded hypothetical terrain from released area. Space-universe counts and terrestrial map area are not interchangeable. Guinness describes No Man's Sky's more than 18 quintillion possible explorable planets and historically records a Minecraft playable-area estimate in billions of square kilometers. Neither is a verified Nightfall achievement.
References: https://www.guinnessworldrecords.com/world-records/422186-largest-playable-videogame-universe ; https://www.guinnessworldrecords.com/world-records/87977-largest-playable-area-in-a-videogame .

## Architecture proposal
- World address: stable world/region identifiers, integer cell coordinates and bounded local offsets. Canonical serialized coordinates must be lossless across JavaScript, native C++ and persistence; use a specified integer encoding with bounds, not unbounded floats. Rendering uses local camera-relative coordinates; server coordinates are independent of render origin. Do not promise mathematically infinite terrain.
- Partition: prototype 256 m cells as a tunable engineering assumption. Generate neighboring cell boundaries using shared deterministic inputs; use hierarchical LOD and asynchronous, cancellable streaming with explicit memory and bandwidth budgets.
- Generator: versioned deterministic seeds, shared elevation/hydrology/road constraints and curated region rules. Authored landmarks, settlements, main-story quests and unique interiors override generated terrain using explicit precedence. Freeze released cell baseline or provide tested migration; durable world changes live in separate server-owned deltas.
- Simulation: spatial interest sets, bounded active NPCs, authoritative zone ownership and transactional handoff. Offscreen systems use bounded coarse simulation, not per-NPC full ticks across the entire world. Same world coordinates can have multiple capacity shards without inflating the measured area.
- Persistence: store changed state and relevant checkpoints; do not materialize the whole world in a database. Cache generated immutable artifacts by content and generator version; enforce bounded caches and safe eviction. Preserve version compatibility, saves and expansion entitlements.
- Content: approved packs add or extend world regions with stable identifiers; avoid invisible walls except where justified by physical or release boundaries. Free exploration remains the core activity; raids are optional operations.
- Native evaluation: Unreal World Partition, HLOD, large world coordinates and PCG are candidates for regional streaming and authoring, not a guarantee that a single engine level supports continental or planetary dimensions. Benchmark a real vertical slice before selecting the final implementation. References: https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine ; https://dev.epicgames.com/documentation/en-us/unreal-engine/procedural-content-generation-framework-in-unreal-engine .

## Provisional scale ladder (engineering proposals, not release promises)
- 1 km²: explorable district, meaningful encounters, seam traversal, reconnect.
- 100 km²: regional streaming and authored/procedural integration.
- 10,000 km²: multi-region addressing, load testing, travel and discovery density.
- 250,000 km²: continental-scale candidate; validate actual traversability and sustainable content production.
- 1,000,000 km² and beyond: long-term stretch target, contingent on quality, resources, benchmark results and platform approvals. Do not describe generated capacity as delivered content.

## Test gates
Deterministic generation across restarts and platforms; negative and extreme coordinate round trips; adjacency and seam continuity; valid collision/navigation; bounded streaming and cache resource use; server-authoritative position and inventory; interruption/reconnect and handoff failure recovery; stable saves after generator and DLC updates. Profile CPU/GPU frame-time percentiles, memory, bandwidth, server tick, travel time and meaningful discovery rate. Test physical PC/mobile and approved console hardware. No new service costs or hardware purchase implied.

Status: design proposal only. No map, runtime code, hosting change, console build or measured record is delivered here.

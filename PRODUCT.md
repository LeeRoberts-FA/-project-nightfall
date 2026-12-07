# Project Nightfall

## Product direction

Project Nightfall is one Unreal Engine game. Unreal Engine 5.8 and the native project in `native/` are the authoritative implementation for gameplay, art, networking, progression, and releases. Do not develop or extend a separate browser game as a competing product.

The existing browser game is a feature reference and migration source. Preserve its useful mechanics and content, then implement and validate them in Unreal before treating them as part of the native game. Keep source assets, licensing records, and the native project architecture intact.

## Player experience

Build a cooperative survival action game in the Blackwater setting with:

- Third-person exploration, responsive combat, and readable controls.
- Solo play and authoritative two-to-four-player co-op.
- Distinct operative roles, infected enemy variants, boss encounters, and mission objectives.
- Persistent character progression, useful equipment, and replayable operations.
- Large connected environments with runtime streaming and room for future provinces, missions, and expansions.
- A polished desktop experience first, with mobile and console support treated as future platform work rather than current compatibility claims.

## Migration baseline and priorities

The Unreal project is the only game-development target. The current native Blackwater Signal experience includes an Unreal third-person operative, a host-authoritative listen-server expedition, three survey objectives, supplies, extraction, three threat levels, hostile patrols, a checkpoint, and generated-component chunk activation. Its world actor currently uses procedural component streaming; manifest `levelPackage` entries are not yet loaded as authored sublevels.

The browser prototype contains additional migration candidates, including Assault, Medic, Heavy, and Scout roles; role abilities; Titan Raid and Blackwater Outbreak operations; wave combat and bosses; armory equipment; and additional mission progression. Port these into Unreal in coherent, testable milestones. The browser remains a read-only reference for these features, not a second shipping target.

The first role-port milestone is implemented in native gameplay: four selectable operative roles provide different health, movement, weapon cadence and damage, plus an authoritative class ability. The role rules have a standalone C++ test that runs in native CI.

## Development and acceptance

- Implement product features in `native/ProjectNightfall.uproject` and its Unreal source/assets.
- Preserve the existing game, asset provenance, and ownership rules; do not replace the engine or create a duplicate project.
- Keep server-authoritative gameplay and replication correct in solo and co-op.
- Add focused portable or Unreal automation coverage for behavior changes; run available builds and tests and state unavailable Editor validation honestly.
- Do not claim a platform, visual quality level, or engine integration without testing it on the target.
- Do not make production, hosting, billing, or paid-service changes without explicit approval.

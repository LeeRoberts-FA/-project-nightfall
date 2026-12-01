# Nightfall — cross-platform expansion architecture (proposed)
Date: 2026-12-01. Owner direction: grow Nightfall beyond the prototype into an expandable cross-platform co-op action RPG, with PlayStation a priority. This design is a proposal, not a claim of console support.

## Confirmed creative direction
- Male central protagonist; preserve existing character identity and backstory when recovered. No new canonical name or biography is assigned here.
- Open-world online RPG inspired by the freedom of Skyrim/Morrowind and shared-world multiplayer, while retaining Nightfall's original military sci-fi setting and combat identity. Arena missions remain as instanced operations inside the wider world.
- See [OPEN_WORLD_ARCHITECTURE.md](OPEN_WORLD_ARCHITECTURE.md) for the proposed world model and staged delivery.

## Decisions and boundaries
- Keep the current Three.js browser game playable; do not replace it until a native vertical slice meets parity. Evaluate Unreal Engine for native PC/PS5 first, with Xbox and mobile as subsequent targets. Console access requires approval and licensed tools. PS4 is a separate feasibility decision, not promised.
- Existing Node authoritative simulation and WebSocket protocol remain the browser baseline. Extract rules and versioned protocol contracts before choosing whether to retain Node for native sessions or migrate to a dedicated engine server. Never let two systems independently own the same match.
- Platform-independent inputs: movement, look, ability, fire, reload, upgrade; device mappings for keyboard/mouse, touch and controller. Console identity, entitlements, platform invites, network transport, storage and certification are adapter boundaries, not game rules.
- Cross-platform availability, cross-play and cross-progression are separate acceptance milestones. First prove compatible PC/web client state synchronization in a test environment; console integration requires official platform policies and approval.
- No new paid dependency, cloud service or purchase authorized by this design.

## Target ownership
Client: input adapters, rendering, animation, audio, presentation, prediction/interpolation only.
Match server: validation, simulation, collision, damage, progression earned during match, authoritative RNG, mission lifecycle.
Account/entitlement service (future): authenticated identity linking, server-validated ownership, inventory, durable progression; store APIs remain platform-specific.
Content catalog: versioned manifests, immutable IDs, dependencies, compatibility, asset references and localization. Match server pins the exact catalog version at match creation; clients verify compatible version and assets. Free updates and paid DLC share a schema but paid ownership is checked server-side.
Asset pipeline: master source files outside shipped client artifacts; platform-specific cooked assets, provenance and license inventory; signed builds and checksums for remote web content, console content through authorized packaging.
Operations: metrics, load tests, crash reports, version rollout/rollback; separate opt-in research data workflow using owned/synthetic data, no player records by default.

## Proposed content contract
Pack metadata: schemaVersion, packId, version, minClientProtocol, dependencies, assetManifest, maps, missions, equipment, classes, enemyTypes, localizationKeys, entitlementPolicy.
Use stable namespaced IDs (e.g. nightfall.base:assault); do not use array indexes as identifiers. Validate references, duplicate IDs, versions, dependency graph and asset integrity in CI. Gameplay stats are resolved by server from trusted catalog, never from client-provided data. DLC maps and cosmetics are initially preferable to paid stat advantages. Matchmaking separates incompatible content versions; free base content always remains playable.

## Delivery order and gates
1. Browser: regression-tested gamepad input abstraction, settings, content catalog schema and base content migration; preserve existing raid/outbreak behavior.
2. Content pipeline: second map using existing mission framework, map-specific collision and spawn validation, content pack integration tests, persistent progression with migration/rollback.
3. Native PC vertical slice: one map, one class, controller navigation, replicated combat and profile benchmarks. Evaluate Unreal Engine footprint, asset rights, dedicated server design and protocol compatibility; decide on engine only after evidence.
4. PlayStation: partner registration, concept acceptance, request dev/test kit, obtain licensed SDK and engine access, implement platform adapter and complete certification. PS5 first is a recommendation, subject to owner review. No retail-console sideload workaround.
5. Expansion: additional zones, equipment, missions, co-op operations; release in measured increments. Increase player capacity only after room/tick/network benchmarks. Cross-platform entitlements and account linking are platform-policy gated.

## Funding and hardware leads (public resources, not commitments)
- PlayStation Partners: https://partners.playstation.net/
- Sony loan hardware: https://sonyinteractive.com/en/news/blog/complimentary-development-hardware/ — subject to approval, concept acceptance and loan terms.
- Epic MegaGrants: https://www.unrealengine.com/megagrants — competitive funding; check submission windows and eligibility.
- AMD graphics plugins: https://gpuopen.com/unreal-engine/ — benchmark compatible native PC targets; do not claim FSR on web or console without verified implementation. Ask AMD developer relations for evaluation hardware, profiling and technical guidance; no promise of sponsorship.
- Handshake: https://joinhandshake.com/ai/data-partnerships/license/ — published target is companies with 20+ full-time employees and 3+ years operating. Ask separately about game/simulation research pilots, cloud compute or equipment loan, not assumed eligibility for the advertised payout. Do not share source, training data or player information before rights/scope review.
- Azure for Students: https://learn.microsoft.com/en-us/azure/education-hub/about-azure-for-students — verify eligible educational subscription and remaining credit; no production workload funded by default.

## Release safeguards
For each change: small branch/PR, unit and protocol tests, full browser gameplay tests, physical device tests, load baselines, asset license checks. Console builds and private SDK artifacts must stay out of public GitHub and public CI. Retain last verified build and rollback path. This document changes no runtime and commits to no external contract.

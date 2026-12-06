# PROJECT NIGHTFALL

![Project branding](assets/branding/portfolio-cover.jpeg)

*Illustrative concept artwork; displayed metrics and interface details are not verified production results.*

Multiplayer co-op action RPG shooter for Handshake AI's **Create a Multiplayer Game** challenge.

## Gameplay
- Play solo or connect 2–4 players from separate devices using a six-character squad code or invitation link.
- Choose Assault, Medic, Heavy, or Scout.
- Defeat the Warden Titan in Titan Raid, contain the Harvester in Blackwater Outbreak, or survey and extract in Blackwater Recon.
- Earn XP to level up and spend points on Damage, Armor, and Mobility upgrades.
- The squad loses if everyone is down and reinforcements run out.

Controls and complete rules must be available **in the game**, before the squad deploys. Desktop: WASD, mouse, E for class ability, U for upgrades. Mobile: two virtual joysticks and touch buttons.

## Deployment requirements
A **persistent Node.js web server with WebSocket upgrades** is required; static hosting by itself is insufficient. Render web service: build `npm install`, start `npm start`, health endpoint `/health`.

## Verification
1. Run `npm test`.
2. Open the deployed HTTPS URL in a private browsing session.
3. On two separate devices/networks, join the same code, deploy, move, shoot, and verify synchronized game state.
4. Play through waves and boss to verify win/loss screens and upgrade mechanics before submitting the URL to Handshake.

**Release validation:** CI checks combat, two-client networking, and rendered browser gameplay. On the main branch it also waits for the exact commit to become public and repeats browser tests against the deployed URL. Independent verification with two real people on separate physical devices must still be recorded before Handshake submission.


## 1.2 — Blackwater Outbreak and reproducible QA

Choose **Titan Raid** or **Blackwater Outbreak**, then set Recruit, Veteran, or Nightmare difficulty before creating a squad or beginning solo training. Outbreak features five escalating infected waves and the Harvester boss, including shamblers, runners, ranged spitters and armored bloaters. Difficulty scaling is enforced by the game server and affects enemy health, speed, damage, wave population, and reinforcements.

Run `npm test` to execute WebSocket protocol / multiplayer checks and the live mode smoke test. The solo smoke test independently connects to the actual local Node server, starts Outbreak on Nightmare and confirms wave/difficulty metadata. It then ensures a second socket cannot join a solo session and checks a two-user co-op match on Recruit. This source is for quality assurance; do not expose test controls or artificial player substitutes to users.

**Deployment caution:** GitHub commits do not guarantee the production version changed. Confirm Render's latest deployed commit is equal to or newer than the current main branch before testing the public URL. The Handshake external-device test still requires two independent real players.

## 1.3 — Quarantine release

Keeps the authoritative Node/WebSocket game and both operations. Adds a stable camera independent of targeting, standing-pose-normalized BAMEN rigged characters, material-based infected variants, a credited M4A1 and destroyed-car model, PBR street surfaces, architectural dressing, rain, shadows, and a cool camera-side character fill that tracks the playable operative without adding shadow passes. Also includes health feedback, boss phases, explicit aim assist, 30-round magazines, automatic/manual reload, synthesized optional gunfire, in-game exit and correct mission result text. Menu key art is separate from gameplay rendering.

`npm test` now runs full Recruit missions against the same authoritative combat tick, collision checks and independent WebSocket movement/ammunition replication. CI captures mobile and desktop combat, checks actual animated bounds and movement, and saves screenshots. These checks do not replace the final Handshake test with two real people on separate physical devices.

The Three.js renderer selects explicit mobile or desktop budgets at startup. Mobile caps device-pixel ratio at 1.25, disables multisampling and shadow maps, limits anisotropy to 2, and uses 240 rain particles / 60 pooled bullets; desktop uses a 1.5 pixel-ratio cap, antialiasing, 1024² shadows, anisotropy 4, and 600 rain particles / 100 bullets. Contact shadows remain on mobile. Automated unit and browser smoke checks assert the selected settings.

## Blackwater Recon

Select **Blackwater Recon** and choose solo training or an online squad. Follow the waypoint through Quarantine Street and the East Industrial Yard. Walk into the three survey rings in any order. Every survey grants XP to the squad, and the first living operative to reach the evacuation pad after all three surveys extracts the team.

The East Industrial Yard also has an open safehouse interior to explore. Follow the marked entrance and floor arrows to find the salvage-cache landmark; low crate stacks provide cover while keeping the route through the doorway clear.

Mission wins are recorded by the server against each operative's profile. Recon extraction permanently unlocks the Blackwater safehouse; cleared operations and the safehouse unlock are shown at deployment and survive server restarts when `NIGHTFALL_DATA_FILE` points to durable storage. Squad leaders can replay the same operation from the mission report or return to deployment to select another.

Standard browser-mapped gamepads support in-mission movement, aiming, firing, reloading, class abilities and camera rotation. Press a button to wake the controller, then use the in-game rules to find your layout. On touchscreens, use the right stick to aim and hold the separate FIRE button to shoot.

The server sends the versioned district layout when the mission starts or reconnects. It owns survey completion, XP and extraction. [The district manifest](server/blackwater-district.json) defines stable landmark IDs, bounds, survey areas and the conversion from game units to meters for reuse in future clients.

## Persistent salvage inventory

Enemy kills award server-calculated salvage: 2 scrap for common infected, 3 for runners, 5 for spitters or drones, 8 for bloaters and 100 for a boss. Scrap is included in the live HUD and mission report, and is shared across that operative's later missions. The browser keeps an opaque profile token in local storage; the server hashes it before saving the inventory.

Blackwater Outbreak also uses a server-authored six-stage roster: five fixed infected compositions followed by the Harvester. Clearing a wave grants every connected squad member a wave-specific scrap bonus (5–50 scrap); the server persists each bonus with the operative's salvage inventory.

The local server stores profiles in `.nightfall-profiles.json`. Set `NIGHTFALL_DATA_FILE` to a file on a durable mounted volume in deployments; ephemeral filesystems lose progression when the service is replaced. The token is a bearer credential, not an account or recovery system, so clearing browser storage loses access to that profile. Operatives can spend 50 salvage to craft persistent titanium plating (+25 max HP) or 100 salvage to install one persistent rifle tuning tier (+15% weapon damage). Purchases are validated and saved by the server.

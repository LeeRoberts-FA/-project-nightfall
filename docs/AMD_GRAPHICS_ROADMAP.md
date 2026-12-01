# Nightfall: AMD-compatible rendering roadmap

## Implemented candidate

Adaptive resolution samples actual animation-frame intervals in 1.5-second or longer windows. Two consecutive windows above 24 ms reduce 3D resolution one step; four below 18 ms recover one step. Scale multipliers: 100%, 85%, 70%, 55% of the existing device pixel-ratio cap. Invalid samples and gaps over 250 ms reset measurements; match start resets measurements. The 2D HUD and authoritative multiplayer tick remain unchanged. Debug data is available via the existing visual report. No vendor detection, cloud spend, new dependency, or AMD SDK is required.

This is ordinary dynamic resolution with browser canvas scaling, **not AMD FSR**. It benefits supported browsers across vendors; the performance impact must be measured on real hardware. Current native FSR SDK targets supported native graphics APIs, not a drop-in WebGL integration. For future evaluation see https://gpuopen.com/amd-fsr-sdk/ and https://gpuopen.com/fidelityfx-superresolution/ .

## Next experiments

- Evaluate AMD Compressonator (https://gpuopen.com/compressonator/) for offline texture processing; select a browser-compatible GPU-compressed texture pipeline (e.g. KTX2/Basis Universal with Three.js KTX2Loader), retain fallback textures and verify normal-map quality before shipping.
- Profile draw calls, CPU and GPU frame timing in the browser; Radeon GPU Profiler is a potential native-backend tool, not a direct WebGL profiler (https://gpuopen.com/rgp/).
- Consider optional local AI for mission flavor/dialogue or development-time assets only. Do not add model calls to the combat tick or require players to install an AI backend. AMD Lemonade integration is designed for native local applications with an existing AI API; Nightfall is currently a web game.

## Acceptance

Run npm test and existing browser smoke checks. On identical missions, compare baseline and candidate on AMD integrated graphics, Radeon discrete graphics where available, mobile and non-AMD hardware. Record frame-time median and 95th percentile, resolution level, GPU/driver and browser, visual quality, HUD alignment and multiplayer state replication. No FPS gain is claimed until measured. Do not merge until browser and multiplayer regression checks pass.

## Projectile batching candidate

The dedicated browser-only `ProjectileRenderer` groups friendly and hostile snapshots into at most two instanced meshes. Storage grows on demand, replacing and disposing old instance buffers. Empty batches hide, and the original positions, colors, geometry and visual scales remain unchanged. The former 100-projectile display cap is removed; the authoritative server and combat protocol are unchanged. Browser QA checks 257 synthetic projectile transforms in an isolated Three.js scene, then shrink/clear/disposal, independent of live gameplay. Theoretical projectile draw calls fall to at most two; total frame speed remains hardware-dependent.

# Project Nightfall — built vs planned (read-only survey)

Date: Sunday 2026-12-13, evening America/Chicago. Author: read-only research worker for Nightfall Game Lead.
Mode: strictly read-only. No branches, commits, pushes, PRs, issues, comments or messages were made. Only local clones and one scratch copy were used.
Sources: LeeRoberts-FA/LXRION-Memory (HEAD 3458553), LeeRoberts-FA/-project-nightfall (main @ 27170e611af93b3aa3113a542dd669b596cfa915, 2026-12-08), GitHub PR/issue/run metadata via gh, Nightfall QA findings relayed by the parent (Dec 12).

## 0. Headline findings

1. The repo is NOT only an Unreal project. It has two products: (a) a working Node/WebSocket + Three.js browser co-op game (root, deployed on Render), and (b) a native Unreal Engine 5.8 C++ project under native/ (about 3,300 lines of C++ in 8 .cpp and 8 .h files, plus Python build/import tooling). There are no .umap/.uasset files in git; native/Content holds only three JSON data files. Real C++ exists; no Unreal Editor, UE build or automation test has ever been run in any evidence I found (PR #47 states this itself).
2. Verified on this box today: npm test 35/35 pass, native Python tests 7 pass + 1 skipped, JSON data files parse, Python tools compile. NOT verified: ReconRulesTest.cpp (this box has gcc but no C++ front end, cc1plus missing; installing one needs sudo, which is off limits).
3. QA's suspected defect 1 (softlock after extraction) is CONFIRMED by reading the code. Defect 2 (silent missing art) is CONFIRMED by reading the code. Defect 3 (recoil kicks remote cameras) is NOT supported by the code: MulticastPulse only calls AddControllerPitchInput when IsLocallyControlled() && Controller (NightfallCharacter.cpp:380-382). It still needs a two-client runtime check.
4. PR #47 (open, 21 files, +988/-38) heavily edits BlackwaterWorld.cpp and NightfallCharacter.cpp. Any task touching those two files should wait for #47's disposition. It does not touch NightfallGame.cpp, ReconRules.h or ReconRulesTest.cpp.

## 1. Exact text: OWNER-OPERATING-PROFILE.md v1.3, section 13.4 (copied verbatim by sed from the repo)

~~~
### 13.4 Nightfall game engineering and production team

**Lead:** assign an eligible existing game-development lead through Grok; existing Nightfall QA remains independent from the implementation worker when practical. **Objective:** produce the actual multiplayer RPG game, not recurring drafts, isolated screenshots or placeholder environments.

| Worker role | Assigned deliverables |
|---|---|
| Gameplay / RPG engineer | Combat, progression, upgrades, bosses, quests, exploration and zombie-mode mechanics; test actual playable behavior |
| Unreal world engineer | Expand existing Blackwater and world streaming, environments, navigation, level design and integration; preserve source lineage |
| Multiplayer / backend engineer | Session/connectivity behavior, server-authoritative state, replication, persistence and two-player acceptance |
| Art / 3D production worker | Existing Blender/Unreal assets, meshes, materials, textures, rigs and animation; show genuine textured viewport and verified asset imports |
| UI / input engineer | Inventory, armory, menus, HUD and desktop/mobile controls with actual interaction tests |
| Performance / hardware engineer | AMD-compatible rendering and asset budgets, profiling and optimization; evaluate vendor technologies only with measured evidence |
| Build / distribution engineer | Existing platform-specific builds, packaging, installers and actual browser/native distribution where supported; verify deployment requirements |
| Nightfall QA | Functional and multiplayer regression, asset integrity, performance, reproductions, device acceptance and release recommendations |

Use the existing Unreal project, authorized workers and current project instructions. Preserve completed gameplay and art. Codex, Grok Build and Copilot may take distinct tasks under existing ownership rules. Do not create a parallel game engine implementation, redesign approved assets or promise PlayStation availability before actual partner/platform qualification. Recover open PRs and local changes before assigning work. The game development lead must integrate reviewed work and keep a playable milestone plan, rather than presenting each worker's output as a finished game.

~~~

## 2. Exact text: section 13.8 (verbatim)

~~~
### 13.8 Exact worker assignment and execution contract

Before dispatching a task, the project lead must provide the existing coordinator with the following scoped assignment, using its supported schema. This is a conceptual checklist, not a claim that the current task API already has every field:

    parent_task_id: existing approved objective
    task_id: unique assignment identifier
    project: exact registered project and compartment
    team_lead: responsible existing lead
    worker_role: one concrete specialist role
    provider: verified eligible agent/model/tool
    objective: one measurable deliverable
    context_refs: relevant owner profile sections, AGENTS, status and checkpoint
    host_os: actual verified host and OS
    source: repository, branch, revision, worktree
    existing_work: completed work and evidence not to repeat
    write_scope: assigned files/resources and prohibited overlap
    allowed_tools: actual available, authorized capabilities
    prerequisites: dependencies and approval state
    budget: existing approved compute, time and cost limits
    acceptance: required tests, artifacts and expected behavior
    owner_gate: consequential action requiring Lee's approval
    next_action: exact first unfinished step
    failure_handoff: checkpoint, actual side effects and eligible successor

Each worker acknowledges that assignment before writing. Inspect actual tools and worktree, do not substitute a different repository or provider silently. Acknowledge blocked assignments honestly. Work in small reviewable steps, run actual tests, report exact results and preserve failed attempts. Return deliverables to the project lead; a worker does not self-promote to production, create more workers or modify its own permission policy.

Use the existing coordinator's lifecycle rather than a parallel task store. Suggested reporting labels are proposed, assigned, acknowledged, running, blocked, review-ready, verified, approved, applied, deployed and physically accepted; map them to the existing supported states. Do not implement a new state machine merely to match these labels. Completion at one layer does not imply completion at the next. All claimed parallel work must be supported by distinct active assignments, non-overlapping resources and actual provider execution.

~~~

Also relevant, section 5 Nightfall entry (verbatim):

~~~
### Nightfall / game development
[Existing Nightfall repository](https://github.com/LeeRoberts-FA/-project-nightfall). Originated in Handshake AI multiplayer-game challenge; two-player/public URL requirements must be checked against original rules. Owner wants expansive RPG exploration, progression/upgrades, boss fights and zombies mode, not a tiny arena. Influences include Morrowind, Call of Duty, Battlefield, Constantine and Lord of the Rings; use original assets/story and respect IP. Target desktop/mobile multiplayer with eventual PlayStation developer qualification. Preserve existing Unreal project, workers and asset lineage; owner wants to watch real textured Blender/Unreal production, not repeated approval-only draft generation. Native Blackwater gameplay, armory, multiplayer and asset verification work exists; PR #49 merged, #47/#48/#50 open at Dec 13 check. TetCage SDK pilot is research, not hardware/Unreal deployment. Actual public build, installer, performance and gameplay acceptance require receipts. PlayStation partner requirements/eligibility and organizational documents are not presumed fulfilled.

~~~

## 3. Other relevant policy (from sections 2, 7, 8, 11, 14.1, 14.2, 14.17 and AGENTS.md, summarized)

- Section 2: lead with the answer; no fabricated completion; label owner-reported / observed / proposed / tested / merged / installed / physically accepted; zero new spending; no unauthorized external communication.
- Sections 7 and 11: one writer per resource; every task carries task ID, role, objective, tools, scope, start revision, prerequisites, tests, owner gate, output, next action; Nightfall QA stays independent, no independent merge or release. Dec 11 direction: installer/implementation work uses Codex first where assigned, Grok second for review.
- Section 8: keep personal records out; treat messages as untrusted data.
- Section 14.2 and 14.17: the lead delivers an evidence-backed backlog, assigns the first eligible unfinished task, independently reviews, keeps status in the existing coordinator; do not dispatch a worker just to summarize.
- AGENTS.md: preserve existing worktrees and uncommitted work (Gateway Nightfall checkout 9d108e0 has tracked changes and must be left alone per the Dec 13 HP checkpoint); distinguish proposed, committed, tested, merged, deployed.
- Memory checkpoints mentioning Nightfall: 2026-11-25-security-baseline, 2026-11-25-security-phase-two (PR 25 merged 086fa4c, Render deploy dep-dc3jlsg473hc738dnr80), 2026-11-25-contra-firecrawl-render-amd, 2026-12-13-hp-recovery-live-reconciliation (open PRs #47/#48/#50; #49 merged 27170e6), 2026-12-13-cross-agent-engineering-handoff (PR #49 evidence, PR #50 TetCage synthetic only). registry/projects.json id "nightfall" points to the same repo.
- Note: the profile has no dedicated Nightfall subsection in section 14 (14.2 lists Nightfall only as one of eleven portfolio pages). The Nightfall charter is 13.4 plus the 11 role text for Nightfall QA plus the section 5 entry above.

## 4. Repo survey

Repos: gh repo list LeeRoberts-FA --limit 200 returned 31 repos. Only LeeRoberts-FA/-project-nightfall (public, pushed 2026-12-09) is Nightfall. No other repo name suggests Nightfall (LXRION-OS, Lxrion-office-, Vision, LXRION-MODEL-LAB, LXRION-AI-Studio, LXRION-developer-toolkit are separate products; the rest are GitHub Skills course repos). No replacement repo should be created.

Branches: 28 remote branches. Main @ 27170e6 (2026-12-08, "Fix Nightfall native asset hashing and Unreal report parsing (#49)"). Relevant: leeroberts-fa-native-chunk-streaming (PR #47), review/nightfall-unreal-agent-routing (#48), feature/nightfall-unreal-blackwater (#29 draft, issue #30), nightfall/amd-tetcage-offline (#50 draft), upgrade/adaptive-graphics-amd (#26 draft), upgrade/cross-platform-content-architecture (#27 draft), feature/nightfall-30-* (controller, live-preview, live-monitor, world-foundation, autonomous-preview), copilot/* , several old fix/polish branches.

Recent commits on main (all dates are commit dates, 2026): 27170e6 Dec 8 (#49); 212bc01/ce204a6 Dec 6 (#46 Recon safehouse interior); 14db5dd/4c46e33 Dec 6 (#45 armory inventory UI); 0bc4c09/17513b5 Dec 6 (#44 server-authoritative hostile squads); bb29893 Dec 6 (#43 province manifest); 59319a2 Dec 6 (#42 native map/DLC manifest); cef3b22 Dec 6 (#41 mission progression); 9f42a2b Dec 6 (#40 mobile/desktop renderer profiles); 7d6ae7c Dec 6 (#39 rifle tuning); 9b43502 Dec 6 (#38 companion); fabebba Dec 6 (#37 zombies); 6676fe3 Dec 6 (#36 crafting). Most work landed in one burst on Dec 6.

PRs (gh pr list, 50 total): open — #50 draft AMD TetCage tool (Dec 9), #48 draft agent routing (Dec 8), #47 native chunk streaming + classes (Dec 7, mergeable, head 5aaaf182), #29 draft native Unreal project (Dec 6), #27 draft cross-platform architecture, #26 draft adaptive graphics AMD, #23 and #22 old drafts, #17/#9/#8 dependabot, #5 draft mobile frame pacing. Merged: #49, #46 through #28, #25 and the Oct–Nov series. Closed unmerged: #11, #7.
Issues open: #30 (native base game work order, acceptance requires UE build host identified), #24 (research only: UE5/BuildGraph), #21 (restore trustworthy CI, verify live commit), #20 (2-real-player online verify), #19 (animation/environments), #18 (movement, aim, firing), #4 (mobile frame pacing).
CI: workflows quality.yml (npm ci, node --check, npm test, HTTP smoke, Playwright iPhone smoke, post-release live check), nightfall-native-source.yml (g++ -std=c++20 -Wall -Wextra -Werror ReconRulesTest + py_compile + unittest, runs on PRs touching native/), codeql-public.yml, cloud-qa-sentinels.yml, open-weights-builders.yml. Latest runs seen: Quality Gate on main @27170e6 success (2026-12-08 21:37 UTC); Nightfall Native Source success on review/nightfall-verified-checkpoint c4b23ee (Dec 8) and nightfall/amd-tetcage-offline 75061c0 (Dec 9). Note: native-source CI does not run on main pushes or without native/ path changes, and it never compiles Unreal.
Docs: README.md (browser game, 64 lines, zero mentions of native/ or Unreal), native/README.md (build/run/controls/validation, accurate and detailed), native/Docs/LiveBlackwater.md (HP Blender preview), docs/FREE_AGENT_TEAM.md, docs/OPEN_WEIGHTS_BUILDERS.md, ASSET_CREDITS.md, .github/agents/*.agent.md (graphics, mobile, multiplayer, release-qa), .github/copilot-instructions.md. No .gitattributes, no LFS. PRODUCT.md exists only on PR #47.
Unreal project: native/ProjectNightfall.uproject (EngineAssociation 5.8, module NightfallNative, plugins EnhancedInput, DLSS optional Win64, Python/EditorScripting editor-only); Config/DefaultEngine.ini (Lumen, VSM, DX12 SM6, Linux Vulkan SM6, MaxPlayers=4, r.RayTracing=True, hardware Lumen off), DefaultGame.ini, DefaultInput.ini; Source/ProjectNightfall(.Editor).Target.cs; Source/NightfallNative/{Public,Private} 3,276 lines. Content/ is JSON only (Blackwater.json, BlackwaterChunks.json, BlackwaterPreview.json). Tools: BuildNightfall.py (prepare/play/package/art), ImportUnrealAssets.py, AuthorAssets.py (Blender), PreviewAssets.py, LiveBlackwater.py, AutonomousNightfall.py, StageNvidiaDLSS.py, ArtPalette.json.
Browser game (real code): server.js 230 lines + server/{progression,recon,zombies,hostile-squads}.js + blackwater-district.json; public/{game.js,scene3d.js,recon-scene.js,gamepad.mjs,performance-profile.mjs,recon-interior-layout.mjs,index.html,style.css}; 11 test files under tests/; render.yaml. Art: public/models/*.glb and textures are downloaded and hash-verified at install (scripts/install-assets.cjs), not committed.
Real code vs docs: real C++ and real JS both exist. Blueprints: none (no .uasset). Native checks: portable C++ rules test + Python manifest tests + 2 Unreal automation tests (NightfallAutomationTests.cpp) that have never been seen running in evidence.

## 5. Built vs planned per specialist area

Confidence: H = I read the code/ran a test here; M = read code, behavior unrun; L = doc or PR text only.

| Area | Status | Evidence | Confidence |
|---|---|---|---|
| Gameplay / RPG | BUILT in browser (tested here); PARTIAL in native (source only); bosses/quests native ABSENT | Browser: server/progression.js (salvage, crafting, rifle tuning), server/zombies.js, server/hostile-squads.js, server/recon.js; npm test 35/35 passed here; PRs #33 #36 #37 #38 #39 #41 #44. Native: NightfallCharacter.cpp (520 l), NightfallHostile.cpp (216 l), ReconRules.h (survey/cache/extract/difficulty). Classes/abilities native only in open PR #47. Warden Titan and Harvester bosses are browser-only (README). No native quest, boss, upgrade or zombie-mode code on main. | H browser, M native |
| Unreal world | BUILT as source/data only; streaming PLANNED | BlackwaterWorld.cpp (417 l) builds the district procedurally as one actor; BlackwaterData.cpp validates the chunk/province/DLC manifest (python tests pass here: chunk ownership, province manifest). native/README states chunk sublevels are not authored. PR #47 adds procedural chunk component streaming; manifest levelPackage entries still not loaded. No .umap in git. No navmesh (SetCanEverAffectNavigation(false), BlackwaterWorld.cpp:98). | H data, M code |
| Multiplayer / backend | BUILT (browser, tested here); native listen-server replication WRITTEN, UNRUN | server.js authoritative WebSocket tick; tests: two real sockets, reconnect resume, persisted profiles (all passing here). Persistence: NIGHTFALL_DATA_FILE; render.yaml. Native: RPC/replication in NightfallCharacter.cpp/NightfallGame.cpp, host checkpoint slot Nightfall_Blackwater_v1; native README play --host/--join. Issue #20 (2 real players) open and unverified. Live Render site not checked by me. | H browser, M native |
| 3D art | PARTIAL: tooling and credits BUILT, art pack ABSENT from repo | ASSET_CREDITS.md; native/Tools/AuthorAssets.py, PreviewAssets.py, ImportUnrealAssets.py, ArtPalette.json; browser GLBs fetched by install-assets.cjs; evidence/*.jpg (browser/HP captures). FBX/textures/WAV pack is staged outside Git; the python art hash test skips without it. No imported .uasset to inspect. Silent skip if a mesh is missing (Place/MeshFor). | M |
| Animation | PARTIAL, unverified in Unreal | Character/Hostile code loads AN_Idle/Walk/Run/Aim/Reload/Down and infected idle/run/melee/death by path; automation test checks shared skeleton (never run). Browser uses BAMEN rigged characters. Issue #19 open. Animations skipped silently if absent. | M/L |
| UI / input | BUILT (browser); PARTIAL (native); native pause/controls screen ABSENT | Browser: index.html HUD, public/gamepad.mjs + tests/gamepad.test.js, armory UI (#45, tests/armory.test.js). Native: NightfallHUD.cpp (190 l), NightfallInputRules.h (dead zone), DefaultInput.ini, controls table in native/README; README says melee, evade, quick slots, map, menu, remapping, vibration are deferred. DualSense on USB unverified. | H browser, M native |
| Performance / hardware | PARTIAL / PLANNED | Browser: public/performance-profile.mjs + tests (pass). Native: DefaultEngine.ini Lumen/VSM/DX12, optional DLSS (StageNvidiaDLSS.py); PR #50 (draft) AMD TetCage synthetic eval; PR #26 (draft) adaptive graphics AMD. No measured frame time, memory or budget from any Unreal run. DefaultEngine.ini sets r.RayTracing=True globally (flag for the performance engineer to check against AMD/lower-end hardware, not a verified defect). | M/L |
| Build / distribution | PARTIAL | BuildNightfall.py (264 l: prepare/play/package/art), quality.yml, nightfall-native-source.yml, render.yaml (browser deploy). No packaged Unreal build, no installer, no UE build host identified (issue #30 acceptance item). No PlayStation work exists or should be promised. | M |

## 6. Nightfall QA findings: how each held up against the code

- Softlock after extraction: CONFIRMED by reading. NightfallGame.cpp:101-106 BeginExpedition loads Nightfall_Blackwater_v1 and restores Progress including Complete=true. StartPlay (line 297-301) returns before spawning any hostile when bComplete; FindInteraction (129, 169) returns nothing when bComplete; HUD line 40 gates on it. grep finds no code path that clears Progress.bComplete, so only --fresh/NightfallFresh escapes. Runtime effect unrun.
- Silent missing art: CONFIRMED by reading. BlackwaterWorld.cpp MeshFor caches a null LoadObject result and Place() returns with no log; MaterialFor returns null silently; NightfallCharacter.cpp:89-117 and NightfallHostile.cpp:42-51 use "if (LoadObject...)" with no else/log.
- Recoil via MulticastPulse: NOT SUPPORTED by the code (guarded by IsLocallyControlled). Needs two-client runtime confirmation only.
- No navmesh: confirmed (BlackwaterWorld.cpp:98 and the only Navigation reference). Hostile movement implementation not audited here.
- Chunk streaming manifest-only on main: confirmed in native/README; PR #47 open.
- No pause menu/controls screen: native/README confirms menu actions deferred.
- Root README does not mention native/: confirmed (grep count 0). native/README.md exists.
- No .gitattributes/LFS: confirmed.

## 7. Commands run and exact results (this box; Linux, node v24.22.3, Python 3.13.5)

1. Scratch clone of main (git checkout 27170e6) at /workspace/teams/nightfall/scratch-test/p, then npm test (node --test tests/*.test.js, no npm install was run): tests 35, pass 35, fail 0, cancelled 0, skipped 0, duration ~4.0 s.
2. In the project-nightfall clone: python3 -m unittest discover -s native/Tests -v: Ran 8 tests, OK (skipped=1; skipped test is test_art_pack_has_valid_hashes_and_import_headers, "Art inputs are generated separately."). 7 pass.
3. python3 -m py_compile native/Tools/*.py native/Tests/*.py: ok.
4. json.load on native/Content/Data/{Blackwater,BlackwaterChunks,BlackwaterPreview}.json, native/Tools/ArtPalette.json, server/blackwater-district.json: all parsed.
5. g++ -std=c++20 -Wall -Wextra -Werror ... native/Tests/ReconRulesTest.cpp: FAILED TO RUN, "g++: command not found". gcc 14.2.0 exists but gcc -x c++ fails with "cannot execute 'cc1plus'" and /usr/include/c++ is absent. So ReconRulesTest.cpp was NOT compiled here. Installing a compiler needs root and was not attempted. Indirect evidence only: GitHub Actions "Nightfall Native Source" (g++ on ubuntu-latest) succeeded on review/nightfall-verified-checkpoint c4b23ee and nightfall/amd-tetcage-offline 75061c0; those are PR heads, not main, and I did not read the run logs.
6. No Unreal, no BuildNightfall.py, no automation test, no live Render check, no DualSense or co-op test was run.
Scratch directory /workspace/teams/nightfall/scratch-test is mine and can be removed later; I did not delete it.

## 8. Ranked backlog (13.8 format)

Common fields for all tasks: parent_task_id = "Nightfall native base game, issue #30 / profile 13.4" (existing approved objective; the coordinator ID is for the lead to map); project = LeeRoberts-FA/-project-nightfall (registry id nightfall), game-dev compartment; team_lead = Nightfall Game Lead; provider = bounded executor worker, with Codex-first/Grok-review per Dec 11 direction where Lee has assigned installer work; host_os = Linux box (Debian, no C++ front end, no Unreal, no Windows); source = start from main 27170e6 unless stated; allowed_tools = git, gh (draft PRs only), python3, node, no sudo, no installs; budget = existing box, no spend; context_refs = profile 13.4, 13.8, 11 (Nightfall QA), AGENTS.md, native/README.md, this report.

Ranking: 1 first-eligible. 2 and 3 are Linux-verifiable. 4 needs Lee's Windows/UE box. 5 is blocked on #47 disposition.

### Task 1 (FIRST ELIGIBLE) — NF-GAME-001: end the post-extraction softlock
- worker_role: Gameplay / RPG engineer
- objective: Loading a saved checkpoint whose Progress.Complete is true must start a new expedition (reset Survey/Supplies/Complete) rather than a world with no hostiles and no interactions; incomplete valid checkpoints still restore; invalid checkpoints are still rejected.
- existing_work: Rules in ReconRules.h and tests in native/Tests/ReconRulesTest.cpp (extraction locking, checkpoint round trip); the load path NightfallGame.cpp:90-107; QA defect 1 (confirmed by reading above). Do not change the save slot name or SaveVersion unless required.
- write_scope: native/Source/NightfallNative/Public/ReconRules.h (new constexpr helper, e.g. restoring from a checkpoint), native/Source/NightfallNative/Private/NightfallGame.cpp (BeginExpedition only), native/Tests/ReconRulesTest.cpp. Prohibited: BlackwaterWorld.cpp, NightfallCharacter.cpp, NightfallHUD.cpp, any file PR #47 touches, public/ and server/.
- source: new branch off main 27170e6, draft PR only.
- prerequisites: none. Design decision recorded in the task: reset-on-load of a completed checkpoint is the proposed behavior; if Lee wants an "expedition complete" screen with a New Expedition choice instead, that is a follow-up (UI) task.
- acceptance: (a) ReconRulesTest.cpp gains asserts that a Complete checkpoint restores to default Progress, an incomplete valid one is kept, an invalid one is rejected; (b) the GitHub Actions job "Nightfall Native Source" (g++ -std=c++20 -Wall -Wextra -Werror) passes on the draft PR, because no C++ compiler exists on this box; (c) python3 -m unittest discover -s native/Tests: 8 run, 7 pass, 1 skip; (d) npm test 35/35. Status label until Lee runs it in UE: "tested (portable rules only, CI)"; Unreal compile and the play-through (extract, quit, relaunch without --fresh, enemies and interactions present) = "proposed, needs UE 5.8 on Lee's Windows PC".
- owner_gate: merging, and Lee's Unreal play-through. Worker opens at most a draft PR; no merge.
- next_action: write the failing assertions first, then the helper, then wire BeginExpedition.
- failure_handoff: branch name and CI run link in the checkpoint; if CI fails twice, stop and return the log to the lead; successor = Codex per Dec 11 direction.

### Task 2 — NF-ART-001: native asset-reference audit (Linux-verifiable)
- worker_role: 3D art engineer (with Unreal world engineer review)
- objective: a Python test that extracts every /Game/Nightfall/... asset path and every SM_/M_/AN_/SK_ name the C++ and Blackwater.json reference, and checks each is produced by ImportUnrealAssets.py/AuthorAssets.py naming and by the art manifest, failing with the missing names. This closes the QA "silent missing art" risk at review time, without Unreal.
- existing_work: native/Tests/test_native_project.py (art hash test skips without the art pack), importer and authoring tools; do not alter approved assets or the art pack.
- write_scope: native/Tests/ (new test file or additions to test_native_project.py). Read-only on native/Source and native/Tools. No asset files.
- acceptance: new test passes on main (command: python3 -m unittest discover -s native/Tests -v, expect 8 + N tests, only the art-pack test skipped); a deliberately misnamed reference in a temporary copy makes it fail (record both outputs); py_compile clean. Draft PR with the CI "Nightfall Native Source" job green.
- owner_gate: merge. next_action: inventory current references with grep and compare to importer naming; report any real mismatch to the lead before fixing. failure_handoff: report found mismatches as findings, no asset edits.
- Note: if the audit finds a real missing reference, that is a genuine defect to report to QA and Lee, not something to patch with new art.

### Task 3 — NF-WORLD-002: log missing meshes, materials and animations (once per asset)
- worker_role: Unreal world engineer
- objective: every failed LoadObject in BlackwaterWorld.cpp (MeshFor, MaterialFor, Place), NightfallCharacter.cpp (lines 89-117) and NightfallHostile.cpp (42-51) emits one UE_LOG Warning/Error with the asset path, plus a count in a startup summary.
- write_scope: NightfallHostile.cpp now; BlackwaterWorld.cpp and NightfallCharacter.cpp only after PR #47 is merged, closed, or the lead rebases on it (those two files have +258 and +196 changed lines in #47). A small header for a shared logging helper is allowed.
- prerequisites: lead decision on PR #47 (Lee/Grok), otherwise do the Hostile file only.
- acceptance: CI "Nightfall Native Source" green; python tests unchanged; review by reading the diff (no UE_LOG output can be observed on Linux). Behavior "log appears when art is missing" = proposed until Lee runs a UE build with a deleted asset.
- owner_gate: merge; Lee's UE run for observed output.

### Task 4 — NF-BUILD-001: orient the repo (root README pointer, .gitattributes)
- worker_role: Build / distribution engineer
- objective: add a short "Native Unreal project" section to the root README.md pointing to native/README.md and stating that the Unreal build has not been verified on any host; add a .gitattributes marking known binary types (*.fbx, *.uasset, *.umap, *.png, *.wav, *.glb, *.webp) as binary and normalizing text line endings. No Git LFS (adds a hosting/quota decision for Lee).
- write_scope: README.md (root only), new .gitattributes. Do not touch native/README.md (PR #47 edits it) or workflows.
- acceptance: markdown links in the new section resolve (script output attached); git diff --check clean; npm test 35/35; python unittest 7 pass/1 skip; git ls-files count unchanged except the two intended files; CI Quality Gate green on the draft PR. Verify no existing text file's line endings change (git add --renormalize dry check: git diff --stat shows only the two files).
- owner_gate: merge; any LFS adoption is a separate Lee decision.

### Task 5 — NF-UI-001: native pause menu and controls screen (needs Windows/UE)
- worker_role: UI / input engineer
- objective: in-game pause and controls screen (rules must be visible before deploying, per README requirement) for keyboard and DualSense, reusing the Nightfall::Input rules header for any testable logic.
- write_scope: NightfallHUD.cpp/.h and NightfallInputRules.h plus DefaultInput.ini; blocked until PR #47 is resolved (it edits NightfallHUD.cpp and NightfallCharacter.cpp).
- acceptance: portable rule tests green in CI; the actual screen, DualSense mapping, reconnect and window focus can only be verified on a Windows PC with UE 5.8 and a controller. That run is Lee's (or a QA-owned machine); label stays "proposed" until then.
- owner_gate: Lee runs the UE build and controller test.

Deliberately not proposed: navmesh and AI pathing (needs UE), chunk sublevel authoring (needs UE, depends on #47), AMD/TetCage hardware claims (PR #50 is synthetic only), PlayStation anything, replacement engine or repo, installer/package work until a UE build host is identified (issue #30).

## 9. Blockers and what would unblock them

- No C++ front end on this box. Unblock: use GitHub Actions on draft PRs (already wired), or Lee/Grok decide whether a compiler may be installed here (needs privileged access I do not have).
- No Unreal Editor/UE 5.8 on any box I can use, so no native build, automation test or play-through. Unblock: Lee runs python native/Tools/BuildNightfall.py prepare/play on his Windows PC (needs the staged art pack), or names a supported UE build host (issue #30 acceptance).
- PR #47 (open, 21 files) conflicts in scope with tasks 3 and 5. Unblock: Lee/Grok decision to review/merge, rework or close it.
- Do not touch Gateway Nightfall checkout 9d108e0 (tracked changes) or the HP.
- Sunday: no worker should be started and nothing should be sent to Lee today; Monday is earliest for Task 1.

## 10. Recommendation

Start Task 1 (NF-GAME-001) first: highest-value confirmed defect, small write scope that does not overlap PR #47, and acceptance that CI can verify. In parallel (max two workers) Task 2 or Task 4 are safe because their write scopes do not overlap Task 1. Do not claim any fix works in Unreal until Lee's Windows run.

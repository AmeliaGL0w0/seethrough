# SeeThrough — complete maintainer handoff (Transparency 0.1.0 → SeeThrough 1.0.0)

**Handoff date:** 2026-11-07  
**Last headset-tested code:** SeeThrough 1.0.0 / Quest Beat Saber `1.45.3_30054`  
**Known good implementation:** [merged PR #6](https://github.com/AmeliaGL0w0/transparencyupdate/pull/6), last test build [#225](https://github.com/AmeliaGL0w0/transparencyupdate/actions/runs/42338692899), source commit `daa3023859259592b828cb7d7ae913fafbd82df1`, merged as `6e4630cf7cf1217bdc1b726c27700dcc5f1d2ace`.  
**Original project:** [Lazycoder744/Transparency](https://github.com/Lazycoder744/Transparency), MIT licensed, originally released as **Transparency 0.1.0**. Retain credits and the existing license.

> **To the next maintainer:** This is a handoff, not a promise of continued support. The owner is stepping away from development after the 1.0.0 merge. A new Beat Saber version may require a port, but please do not treat untested version bumps as compatible. The important priority is to **preserve the tested behavior**, especially the very specific failed-level restart handling. There is no requirement for the previous maintainer to provide future fixes.

## 1. What this project is, and where the history begins

SeeThrough replaces the Beat Saber Quest environment with the headset's real-world passthrough feed using Meta/OVR's **reconstructed passthrough underlay**, transparent camera clearing, and carefully scoped removal of scenery. It retains gameplay objects such as notes, sabers, HUD, and interaction logic, and offers independently controlled menu and gameplay passthrough, color LUTs, outlines, protected-map rules, and optional boundary suppression.

This history spans **two repositories**. Original **Transparency 0.1.0** was publicly released by LazyCoder744 on 2026-05-06 for Quest Beat Saber **`1.40.6_6407`** (a 1.40.8 package was attached too; the release said only 1.40.6 was verified). The initial mod had a gameplay setup on/off toggle, contrast/brightness/opacity-style controls, passthrough and renderer filtering. Its first public release is [here](https://github.com/Lazycoder744/Transparency/releases/tag/release). This fork began as a **source port** of that project to Quest **1.45.3**, not as an independent rewrite of 0.1.0.

The fork's first commits include exploratory source-port scripts and short-message commits (`a`, `b`, etc.). Those commits are **not individually numbered public releases**. The first organized in-repository port baseline is **0.2.0**. The 0.4.0 milestone exists as git commit `8757d354ba5b664a60418a58ef76d0a78217af9f`; the repository did not expose GitHub Release objects during handoff. Do not confuse project package versions, commits/branches, and actual published GitHub Releases.

At handoff, the working branch was merged into `main` by PR #6. There is no separate 1.0.0 GitHub Release object in this repository at this point; use the merged commit and #225 build as the reproducible baseline. **No code change is needed merely to complete this handoff.**

## 2. Chronological engineering history — from 0.1.0 onward

The entries below are feature-level history assembled from commits, contemporary README/test docs, and the **final source**. When an early prototype was abandoned, that is stated explicitly. The final source always takes precedence over obsolete historical documentation.

### 0.1.0 — original Transparency (upstream)

- Original native Quest mod using **Scotland2**, **beatsaber-hook**, BSML, custom-types and OVR passthrough; gameplay-only passthrough, an in-game toggle, brightness/contrast/opacity and related controls.
- Target package **Beat Saber 1.40.6_6407** with an attached experimental 1.40.8 QMOD. Quest 2 was the verified target in the original release; Quest 3 support was anticipated rather than confirmed there.
- Users needed to grant **“Passthrough to headset cameras”** in MBF/QuestPatcher and repatch the Beat Saber APK. Merely installing the QMOD cannot add headset-camera privileges.
- Its 1.40.6-specific `OVRManager` premultiplied-alpha eye-FOV accessors became unavailable in later versions. The fork removed that API dependency rather than forcing old IL2CPP methods into 1.45.3.
- The original source/README and release are the authoritative record for 0.1.0. **This fork does not contain a separate complete sequence of upstream pre-0.2.0 releases**.

### 0.2.0 — buildable Quest 1.45.3 port

- Began with an experimental **`apply_port.py`** patcher that cloned/modified upstream source; the earliest work was explicitly uncompiled due to missing local QPM, NDK and networking. Later commits replaced that method with an actual source checkout and GitHub Actions CI. Those preliminary patch scripts are historical, not the current build path.
- Updated target to **`1.45.3_30054`**, `bs-cordl ^4503.0.0`, Android **NDK 29.0.14206865**, Unity 6 / 6.3 definitions, modern beatsaber-hook/BSML/custom-types/config-utils/Scotland2 dependencies and their headers.
- Removed removed OVR eye-FOV alpha accessors; retained transparent camera clears and the OVR passthrough layer path. Maintained legacy internal mod ID **`transparency`** and `libtransparency.so`.
- Added working QPM restore + CMake/PowerShell build + GitHub Actions compilation and QMOD artifacts. The owner subsequently confirmed the clean 1.45.3 baseline could compile and launch.
- Relevant historical baseline: [`142385e`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/142385e7c3c) and its contemporary README. Old codegen/NDK lockfiles must not be reused with new game assemblies.

### 0.2.1–0.2.2 — gameplay scenery removal and HUD placement

- Replaced the simple visual/renderer hiding approach with **EnvInfo 0.12.8-informed GameObject cleanup**: find a real gameplay `Environment` by locating its HUD root, preserve critical installer/UI/controller branches, deactivate decorative environment children, and track all changes for restoration.
- Implemented **Linkin Park (original, not LinkinPark2) HUD positions** for gameplay score/energy/combo/multiplier/progress panels. Preserve original rotation and scale; special **`FlyingGameHUD`** layouts such as Glass Desert are exempt from conventional child repositioning.
- Early versions exposed separate experimental `hide_scene_objects` and `linkin_park_hud` settings. The final 1.0.0 implementation no longer exposes them as independent switches: cleanup follows the effective gameplay passthrough policy and saved original transforms/states are restored when the effect ends.
- The v0.2.2 gameplay cleanup was reported Quest-tested by the v0.2.3 README; broad legacy renderer filtering was removed. **Do not reintroduce global renderer disabling:** it breaks scene/gameplay behavior and makes restoration unpredictable.
- Historical source and reference data: [`855b586`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/855b5864643), `docs/LinkinPark-HUD-reference.json`, `docs/HUD-coverage-report.json`.

### 0.2.3–0.2.5 — menu passthrough becomes independent

- Added **Gameplay Passthrough** (`enabled`, default ON) and **Main Menu Passthrough** (`menu_enabled`, default OFF), with distinct camera clearing, removal and restoration by scene. Menu OFF on startup must be fully opaque; transitions may not inherit gameplay state.
- Initial menu cleanup used tentative decorative names because EnvInfo did **not** document menu hierarchies. Subsequent Quest testing narrowed this to **seven exact verified paths** (listed in `4.5`). Protect menu UI, logos, avatar and unrelated mod controls.
- Added `MainMenuViewController::DidActivate` handling and then a persistent **`SeeThroughMenuTicker`** so navigation to Solo/Mods/settings still has an overlay submission/retry loop when the main landing controller isn't active. Uses the known `Wrapper/MenuEnvironmentManager` hierarchy as a menu sentinel; `UnityEngine.Scene::get_isLoaded` was not available on this codegen.
- Menu OVR layers sometimes had ID **0** before the compositor was ready; bounded retries were added rather than failing the first initialization.
- Rebranded the user-facing mod from **Transparency** to **SeeThrough**. Internal ID and library filename **remain `transparency` and `libtransparency.so`** intentionally for backwards-compatible settings/loaders.
- Early “restore menu core before level” debug A/B setting was temporary. Normal versions restore menu decorations before gameplay, with `MenuEnvironmentCore` temporarily deferred to prevent fog leaking into gameplay. The debug toggle was eventually removed.
- Key point: the main-menu toggle must actually **call the normal full OFF path**: the later attempted permanent-OVR-overlay approach caused passthrough to remain visible even with the toggle OFF.
- Historical documents: [`c09e4bc`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/c09e4bc3bc9), `MENU_PROBE_README.md` (diagnostic names there may be obsolete).

### 0.2.6–0.2.7 — disappearing rings, menu restoration

- Some rings in **The First / DefaultEnvironment** originate under `GameCore`, outside the usual gameplay `Environment` subtree. Initial name-based GameCore-clone hiding was insufficient.
- Changed to locate real **`TrackLaneRing`** components, disable their GameObjects and rescan briefly for delayed/pooled instantiation; **do not disable the ring manager or arbitrary GameCore objects**.
- An earlier headset log reported **45 ring objects hidden** in The First. Modern code bounds the scan to a short startup window rather than scanning every frame.
- Promoted menu-core restoration-before-gameplay from experimental toggle to standard behavior; removed the old debug configuration key.
- `0.2.7` diagnostics covered menu retry, rings and cleanup, but most verbose probes were subsequently deleted for performance. Do not expect old `TRACK_RING path=` / `MENU_PROBE` strings in 1.0.0.
- Milestones: [`5c78731`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/5c78731877c), [`6e74c50`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/6e74c500e8c).

### 0.3.0 alpha series and 0.3.0 — alternate modes, performance, freeze protection

- **Alpha 1–2:** investigated missing/different gameplay lifecycle callbacks in **Campaign** and built-in **Tutorial**, where `GameplayCoreInstaller` / `StandardLevelGameplayManager` aren't guaranteed to behave like Solo. Added menu-hierarchy-based state recovery and alternative gameplay detection; still gate passthrough on map policy.
- **Alpha 3–4:** prevent dereferencing Unity objects from already-unloaded scenes when Campaign returns; refresh environment cleanup on restart/new scene setup. Protect HUD-containing environment branches, tutorial interaction/mirror/floor subtrees and the tutorial `Construction` special case.
- **Alpha 5:** stop repeatedly traversing large scenes through nonstandard-manager tickers. Restrict expensive cleanup to a bounded delayed pass; keep XR submit/retry separate from hierarchy traversal.
- **Alpha 6:** limit expensive `TrackLaneRing` scans to the **first second of real ring scanning** after environment creation, reopening only when a new environment loads.
- **Alpha 7 / stable:** introduce a native **`FreezeGuard`** on level-exit transitions. After **7 seconds** of missing Unity heartbeat, it launches an external same-UID `/system/bin/sh` helper to STOP and then CONT the Beat Saber process (about 0.2 s pause). A watchdog thread cannot safely call Unity APIs and cannot self-`SIGCONT` after `SIGSTOP`; spawning the external helper first is intentional. No root/ADB is required for the signals, but behavior is device/OS-sensitive and should be reviewed before porting. It is **not a substitute for fixing a genuine lifecycle deadlock**.
- Stable **0.3.0** was committed at [`728fc5f`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/728fc5ffb8a). Original alpha verification documents remain under `docs/0.3.0-alpha*-testing.md`. Later prerelease notes are **historical**, not current release gates.

### 0.4.0 alpha series, RCs and stable — safety and visual correctness

- **Alpha 1:** subscribe to **SongCore's selected beatmap/difficulty metadata**, classify Chroma/Noodle Extensions/Vivify required or suggested maps, and add safe **MetaCoreBS per-play score submission blocking** when a user overrides requirements. Unknown metadata fails closed; installed mods or map titles are **not** evidence that a map is safe.
- **Whitelist follow-up:** once-only HTTPS download of **BeatSaver playlist `1001998`**; grants an exception to the exact SHA-1 map version/hash, never a song title/BSR ID. Network/parse failure falls back to normal map protection.
- **Alpha 2:** for 90°/360° levels, suppress only pooled **`BeatLine` TubeBloomPrePassLight** output after vanilla updates. Do not disable `BeatLineManager` or the pooled object: those maintain rotation and note timing.
- **Alpha 3:** fix **GridEnvironment**: early experiments disabled/destroyed cube roots and broke controllers. Final approach suppresses renderers and TubeBloomPrePassLight visuals for exact EnvInfo cube sets, leaving animation/lighting/controller objects intact; hooks intercept late renderer re-enables and light color events.
- **Alpha 4:** keep passthrough alive through song-finish/results transition, instead of destroying it immediately on finish. Teardown belongs at actual gameplay destruction. Improved CI version assertions and cancelled superseded builds.
- **Alpha 5:** independent **RGB / HSL / HSV** 3D passthrough color LUT plus brightness/contrast and BSML UI, with a GC-rooted LUT, identity-based reapply on overlay recreation and suppression of redundant unchanged uploads. Numerous alpha.5 commits corrected BSML list/spacer sizing, hue handling, dropdown API and header compatibility.
- **RC1–RC3:** integration testing exposed a **TutorialEnvironment** failure: built-in tutorial did not have a normal launched `BeatmapKey` / installer and was classified Unknown, so cleanup never ran. The resolution verifies **both** `TutorialEnvironment` and a **live TutorialController**, without allowing custom maps using that environment to bypass protection. Floor/mirror/`PlayersPlace` are preserved. Keep tutorial verification narrow and fail-closed.
- Stable **0.4.0** commit: [`8757d35`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/8757d354ba5b664a60418a58ef76d0a78217af9f). This is the last named in-repository 0.4.0 baseline before the final 1.0.0 feature/cleanup series. See `docs/0.4.0-rc1-regression.md` and `docs/0.4.0-rc3-tutorial-policy.md` for diagnoses, **not current test expectations**.

### 0.4.0 → 1.0.0 — merged PR #6, with final fixes

- **Cross-mod integration:** added a thread-safe current-scene passthrough status export, and optional dynamic GraphicsTweaks notification so a compatible GT can optimize its depth handling without assuming its presence. No hard runtime dependency on GT.
- **Level-load stutter reduction:** build one index of transform names/children/HUD-containing ancestors instead of an O(N²) repeated full-hierarchy lookup. Do only first settled cleanup + one bounded retry during standard gameplay, and sparse bounded alternative-mode cleanup and ring scans. This eliminated expensive repeated scans during Solo/Party/Campaign entry.
- **HUD polish:** unify original LinkinPark HUD panel offsets across tested environments, preserving FlyingGameHUD exception. Hide **`BG` and `Top`** under `EnergyPanel` / `LeftPanel` / `RightPanel` while passthrough is active. Previously experimented with cloning/re-scaling HUD backgrounds; **reverted** that and returned to reversible deactivation of existing GameObjects.
- **UI organization:** move detailed customization (color modes, LUT, outlines) into dedicated main-menu **SeeThrough** customization flow/panel. Keep gameplay/menu and protected-map override toggles under **Solo → Mods → SeeThrough**.
- **Contextual boundary suppression:** request boundary hidden only when a usable passthrough underlay is being submitted; restore on OFF, blocked map, scene exit, and error/failsafe. Use a direct OVRPlugin request and sync the OVRManager property when one exists; bounded retry if a request is rejected. Does **not** require GraphicsTweaks. See manifest notes below.
- **Static RGB outlines:** opt-in `Outline Effect` with configurable independent RGB color, rendered via OVRPassthroughLayer edge rendering.
- **Health-reactive outlines:** mutually exclusive opt-in `Outline flash on health loss`, triggered by actual `GameEnergyCounter` normalized energy deltas (not simply missed-note callbacks): damage flash; critical-energy continuous red pulse; smooth recovery; ramp to solid red at death; hold full red on genuine failed-results panel then fade on departure. Durations in current code: damage flash **0.8 s**, recovery **0.8 s**, zero-energy ramp **0.4 s**, pulse **0.20–0.65**; result fade **0.4 s**. Static RGB and health-reactive red must **not be mixed**.
- **MenuFeet preservation:** when menu decorations are hidden, temporarily reparent the **original** `MenuFeet` to the safe menu wrapper, restoring its original parent later. An isolated `DontDestroyOnLoad` gameplay clone provides feet visuals in otherwise transparent gameplay. The clone strips PlatformId, BuildId, BuildLabel/version-like metadata and places `Feet` markers at local Y=0; the menu original is not mutated.
- **1.0.0 cleanup:** removed obsolete diagnostic hooks/scans, redundant state, unused opacity/saturation config fields, and prerelease-only logging, while retaining bounded overlay audits. Updated manifests and CI version assertions to stable **1.0.0**.
- **One experimental shortcut was explicitly reverted:** silently forcing `No Effects` for lightshows when passthrough was allowed. Do **not** resurrect it without new consent and dedicated testing; preserve players' chosen options and map behavior.
- **Critical lifecycle regression/fix (Nov 7):** failed level → immediate auto-restart could destroy an auxiliary `OVROverlay` while Unity's camera-rendering callback still referenced it, causing repeated `OVROverlay.TrySubmitLayer` null references and only passthrough visible. The broad “keep all overlays permanently alive” experiment (builds #209–#219) fixed restarts but **broke Main Menu Passthrough OFF** and gameplay → opaque menu, including attempts using `hidden`, `OverlayType.None` and texture opacity. **Those commits were reverted.**
- **Final targeted solution, build #225:** retain ordinary full ON/OFF behavior (equivalent to #223/#205), and *only* hold/reuse an active auxiliary overlay when the actual standard game manager reports a failed song and the next destination is likely immediate gameplay. On a real return to menu, tear down normally. Tested on the Quest for many combinations and log-verified as described in `6`. Do **not** change this back to an always-on overlay.

### Historical comparisons / chronological anchors

| Milestone | Useful anchor |
| --- | --- |
| Original public 0.1.0 | [Upstream release](https://github.com/Lazycoder744/Transparency/releases/tag/release) |
| First 1.45.3 0.2.0 source baseline | [`142385e`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/142385e7c3c) |
| 0.2.1 environment/HUD | [`855b586`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/855b5864643) |
| 0.2.3 independent menu option | [`2e8811b`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/2e8811b6c4e) |
| 0.2.5 overlay ticker | [`c09e4bc`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/c09e4bc3bc9) |
| 0.2.7 rings | [`5c78731`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/5c78731877c) |
| 0.3.0 | [`728fc5f`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/728fc5ffb8a) |
| 0.4.0 | [`8757d35`](https://github.com/AmeliaGL0w0/transparencyupdate/commit/8757d354ba5b664a60418a58ef76d0a78217af9f) |
| Entire final post-0.4.0 work | [Compare 0.4.0 → merged 1.0.0](https://github.com/AmeliaGL0w0/transparencyupdate/compare/8757d354ba5b664a60418a58ef76d0a78217af9f...6e4630cf7cf1217bdc1b726c27700dcc5f1d2ace) |
| All fork changes (initial commits → merge) | [Compare first fork commit → 1.0.0](https://github.com/AmeliaGL0w0/transparencyupdate/compare/01bfcf34ebf9c517deea5d7be7bee4012e5507bd...6e4630cf7cf1217bdc1b726c27700dcc5f1d2ace) |
| Final head/test | [PR #6](https://github.com/AmeliaGL0w0/transparencyupdate/pull/6), [build #225](https://github.com/AmeliaGL0w0/transparencyupdate/actions/runs/42338692899) |

## 3. Current source layout and ownership

| File | Responsibility |
| --- | --- |
| `src/main.cpp` | Central state machine, hook installation, underlay/OVROverlay, camera scene cleanup, menu ticker, HUD/feet/rings/Grid/BeatLine, boundary, outlines, UI, GT integration, conditional failed restart. **Read this first.** |
| `src/map_policy.cpp` + `include/map_policy.hpp` | SongCore selected-difficulty classification, launched-key verification, passthrough eligibility, MetaCore score guard, verified built-in Tutorial fallback. |
| `src/playlist_whitelist.cpp` | Once-only HTTPS BeatSaver playlist fetch, 40-hex SHA-1 validation, fail-closed hash membership. |
| `src/color_lut.cpp` | RGB/HSL/HSV 16³ color LUT, brightness/contrast transform, persistent GC root, dirty detection, overlay identity/ID reapply. |
| `src/freeze_guard.cpp` | Detached native watchdog with 7-second Unity heartbeat threshold and external STOP/CONT shell helper. |
| `include/modconfig.hpp` | Persisted settings and defaults; see `4.8`. |
| `mod.json` / `mod.template.json` / `qpm.json` | Runtime ID, QMOD/package version and dependencies, Quest target, NDK and build scripts. |
| `CMakeLists.txt` and `cmake/*` | C++23 native build, Unity/Quest toolchain, symbols and strip/debug targets. |
| `scripts/*.ps1` | Build, QMOD package, ADB logging and tombstone tools. |
| `.github/workflows/build.yml` | Clean compile, manifest consistency, QMOD ZIP validation, uploads. |
| `docs/*-testing.md` | Historical regression/diagnostic records; some refer to code now removed. |
| `README.md` | Short user-facing overview. |
| `LICENSE` | Original project's license; preserve attribution. |

**Important naming convention:** user-facing “SeeThrough”, **`mod.json.id = transparency`**, CMake project/library **`transparency` / `libtransparency.so`**, logcat tag **`Transparency`**. Do not casually rename those internal values: configs, old installation expectations and GT consumers can depend on them.

## 4. How version 1.0.0 works internally

### 4.1 Boot → scene state → compositor

1. `setup()` initializes config-utils, loads saved settings, and seeds the LUT.
2. `late_load()` installs hooks, starts the freeze guard, subscribes to SongCore map selection, registers BSML Solo and main-menu UI, and initializes custom types.
3. `EffectShouldRun()` is the **central visibility policy**: in gameplay, require `gameplayPassthroughEnabled` **and** `MapPolicy::AllowsPassthrough()`; in menus, require `menuPassthroughEnabled` or a genuinely active failed-results outline hold/fade. Distinguish policy from an actual submitted layer.
4. `EnsurePassthroughLayer()` checks Meta OVR capability/init state, builds a `DontDestroyOnLoad` GameObject with one `OVRPassthroughLayer`, sets reconstructed surface, `OVROverlay::Underlay` and composition depth -100; it only calls managed `Awake` if the auxiliary overlay is absent. **Do not manually invoke `OVRPassthroughLayer.OnEnable` or `OVROverlay.OnEnable`.** Unity owns activation callbacks.
5. `SetPassthroughVisible(true/false)` manages `OVRManager::UpdateInsightPassthrough`, component hidden state, and crucially **GameObject.SetActive(visible)**. With OFF it restores boundary and permits normal native overlay/session teardown. With ON it syncs style and tries creation/submission.
6. `TryCreateOverlayLayerDirectly` / `SubmitOverlayLayerDirectly` keep the compositor underlay alive when eligible. When OVR reports layer ID 0 / pending init, the ticker retries within bounded windows. `MakeCameraClearsTransparent` changes eligible game cameras; `RestoreCameraClears` restores saved values.
7. `PublishPassthroughForScene` provides a thread-safe atomic snapshot to optional GT and notifies its callback if present. It is not a substitute for OVR's own layer state.

The **passthrough compositor** draws behind transparent Unity pixels; changing scenery alone is not enough without proper camera clears and layer submission. Likewise, transparent clears with no submitted underlay may show an incorrect void. Do not assume all OVR error logs are fatal: check current-layer ID, state transitions and headset behavior.

### 4.2 Standard gameplay versus nonstandard gameplay

- Normal path: `GameplayCoreInstaller::InstallBindings` runs its original installer, reads the **actual launched BeatmapKey and characteristic** (90/360 detection), lets MapPolicy snapshot the per-play restriction, then invokes `EnterLevel("GameplayCoreInstaller")`.
- `EnvironmentSceneSetup::InstallBindings` identifies environment name/Grid status and hooks refresh, but **must not directly start an alternative gameplay session** merely because the menu disappeared. During fail/restart it can fire before the actual gameplay installer; doing so incorrectly classifies mod-required maps as Unknown and can block passthrough. It now only arms a pending fallback.
- `MenuTicker` starts a nonstandard fallback only after **two consecutive menu-absent samples** if the real installer did not take priority. This is for Campaign/Tutorial and other unusual managers, not an excuse to ignore launched-key verification.
- `StandardLevelGameplayManager.Update` performs one delayed environment cleanup pass after scene stabilization, at most one later retry, bounded TrackLaneRing scans, then frame-level OVR submission. `HandleSongDidFinish` keeps the underlay until actual manager teardown (some results transitions stop gameplay Update).
- On manager `OnDestroy`, `ExitLevel` resets score policy / cleanup / camera states and restores menu decorations; Campaign fallback discards destroyed scene pointers rather than touching orphaned Unity objects.
- Tutorial is special: require `TutorialEnvironment` **plus an actual live TutorialController` to override an otherwise-Unknown alternative policy. The scene name by itself can be used by a custom map and must not whitelist one.

### 4.3 The **failed → auto-restart** exception: protect this

The original bug was specific: fail a very short level just before its natural end, with **No Fail disabled**, let the game immediately restart. Normal `SetPassthroughVisible(false)` destroyed/recreated an auxiliary `OVROverlay` and sometimes left a stale camera-render callback subscribed. The symptom was **only passthrough visible, with notes/HUD/game rendering gone**, plus hundreds of `OVROverlay.TrySubmitLayer` null references.

**Final conditional algorithm (build #225):**

- `StandardLevelGameplayManager_OnDestroy` reads the **actual** manager state: `gameState == 5` or `levelEndStateType == 2` means failure. Set `failedRestartOverlayHoldPending` only when we were in gameplay, the effect was really active, a layer exists, **and actual menu hierarchy has not loaded**. No result-panel guesswork.
- `ExitLevel(..., preserveOverlayForFailedRestart=true)` / `DisableEffect` skip only the **underlay shutdown** for that suspected immediate restart. Still restore boundary, publish scene visibility OFF, restore HUD/scenery/cameras and reset temporary effects/policies.
- On the next `EnterLevel`, **reuse** only when pending, launched through `GameplayCoreInstaller`, not already in menu, gameplay setting ON, and MapPolicy allows passthrough. Clear the pending flag either way. Avoid the destructive OFF→ON layer cycle only in this case.
- If a real menu arrives, `EnterMenu` clears pending and runs the **normal OFF** teardown when menu/effect settings do not request passthrough. Menu ON can continue using the layer as expected.
- **All regular toggles, normal level exits, non-failed results, and gameplay→opaque menu keep the original full OFF path.** Never turn the restart fix into globally permanent passthrough.
- Log probes: `FAILED_RESTART destroy ... failed=1 hold=1` followed by `FAILED_RESTART enter ... pending=1 reuse=1`; the overlay audit should read **total=1 tracked=1 stray=0** across this particular handoff. Preserve the known good [#225 code](https://github.com/AmeliaGL0w0/transparencyupdate/commit/daa3023859259592b828cb7d7ae913fafbd82df1) as a comparison.

**Regressions not to repeat:** build #205 (manager installer classification fixed, restart overlay callback bug remained); #209/#213 (“never deactivate OVR overlay”, restart worked but menu ON→OFF stuck); #215 (OverlayType.None ineffective); #217 (textureOpacity=0 ineffective); #219 (reapply OFF on menu entry ineffective). #223 restored menu toggles but reintroduced restart crash. **#225 alone combined both tested behaviors.** The intermediate experiments are in git history but **not current design**.

### 4.4 Gameplay environment/HUD cleanup

- `ApplyEnvironmentAndHudLayout` indexes one `FindObjectsOfType<Transform*>(true)` snapshot by names, parent-child adjacency and HUD-containing ancestors, then processes only verified `Environment`/`GameHUD` roots. Avoid the old O(N²) repeated traversal on Quest.
- Move the HUD root to origin, use verified LinkinPark positions for known child names, and **do not** override special `FlyingGameHUD` child layouts (rotational maps/Glass Desert). Save original positions before changing them.
- Hide tested environment children but preserve known setup/installers and anything containing gameplay UI; `RestoreHiddenSceneObjects` and `RestoreHudLayout` reverse changes on exit or OFF.
- Hide decorative HUD `BG` and `Top` objects only when their parent is `EnergyPanel`, `LeftPanel`, or `RightPanel`, retaining text, meters and controls. Do not clone HUD backgrounds; that experiment was reverted.
- `TrackLaneRing` components are a separate cleanup path because many render outside the EnvInfo environment root. Scan only during the early bounded window. Leave managers and note systems intact.
- `GridEnvironment`: only exact Cube2dLeft/Right/Front (+TP_Variant) under their Environment scope; suppress renderers and TubeBloomPrePassLightWithId visual payload while preserving controllers, hooks for late reenable/lighting updates. Never destroy entire cube roots to hide bloom.
- 90°/360°: after vanilla `BeatLine.ManualUpdate`, zero the light's alpha for these maps; preserve pooled object updates and gameplay rotation tracking.
- Tutorial: verified built-in path preserves floor, mirror, `PlayersPlace`, etc., while removing tested decorative branches; alternative maps remain protected.

### 4.5 Menu environment and MenuFeet

`ApplyMenuDecorationsCleanup` intentionally matches **only** these seven full hierarchy paths:

1. `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/MenuFogRing`
2. `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BackgroundGradient`
3. `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BasicMenuGround`
4. `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/Notes`
5. `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/PileOfNotes`
6. `Wrapper/MenuEnvironmentCore`
7. `Wrapper/MenuCore/Origin/MenuMainCamera/DustPS`

It rejects protected UI/logo/avator-like hierarchies and tracks only objects that were active, making restore reversible. Before gameplay, most decorations are restored but `MenuEnvironmentCore` may be kept deferred to prevent fog leaking below the playfield. Full restoration occurs at menu return/OFF.

`CacheGameplayMenuFeet` finds the original each new menu scene but creates a **single isolated persistent gameplay clone** once. Reparent only the original MenuFeet when an otherwise-hidden menu ancestor would hide it, then put it back later. Remove version/build metadata from the clone alone; align `Feet` marker Y=0 in that clone alone. Restoring a destroyed old menu Transform is unsafe: re-find originals after scene reload.

### 4.6 Map policy, whitelist and score safety

`src/map_policy.cpp` classifies **selected difficulty** requirements/suggestions via SongCore (normalize case and punctuation). Recognized protected mods are `Chroma`, `NoodleExtensions` and `Vivify`. Categories: Normal, ChromaSuggested, Required, Unknown, NoMap. At play start, verify the selected identity against the **launched** `BeatmapKey` (levelId, gameplay type, characteristic, difficulty) and custom flag. On custom mismatch/missing metadata use Unknown — **fail closed**.

Default: block passthrough on protected/Unknown custom difficulties. With opt-in **Allow Passthrough on Modded Maps**, allow classified Required or ChromaSuggested; **Unknown still fails closed**. If a Required map is overridden while gameplay passthrough is ON, `MetaCore::Game::DisableScoreSubmissionOnce("SeeThrough")` prevents score submission for that play (including cooperating leaderboards). Chroma-only suggestions can be overridden without requiring that block. MetaCore owns expiration on gameplay-scene-end; do **not** prematurely clear the ticket at `OnDestroy` because score upload can be later.

`src/playlist_whitelist.cpp` makes a **single** startup HTTPS request to `https://api.beatsaver.com/playlists/id/1001998/download`, parses at most 8 MiB, keeps valid 40-character hexadecimal hashes, and matches `custom_level_<SHA1>` exactly (case-insensitive). No title/BSR/“same song” exceptions. If unavailable, normal protection applies; a network failure must never silently allow all maps.

The 1.0.0 policy includes a scene-accurate read-only GT export; **do not introduce side effects while merely asking whether a map is eligible**. A temporary experiment silently forcing “No Effects” lightshow was reverted and is absent.

### 4.7 Color LUT, outlines and results

- `src/color_lut.cpp` produces a **16×16×16 RGB LUT** (4096 entries, R fastest). RGB mode scales channels; HSL adjusts hue, scales saturation and shifts lightness; HSV adjusts hue, scales saturation and value; brightness and contrast are applied afterward and clamped.
- The LUT is GC-rooted via `safe_ptr`. Cache the last layer pointer, auxiliary overlay pointer and native layer ID so overlay recreation triggers reapplication even when settings values are unchanged. Skip allocations and uploads on unchanged callbacks. Opacity is **fixed at 1.0** in current code; old user-facing opacity/saturation settings were removed.
- `ApplyPassthroughVisualStyle` combines LUT and **one** outline mode: static user RGB OR dynamic health red. Exclusive config logic avoids adding both.
- Health animations use actual energy before/after `ProcessEnergyChange`. Critical threshold <=0.35, miss/damage flash 0.8 seconds, red pulse 0.20–0.65 while critical, recovery 0.8 seconds, zero-energy death ramp 0.4 seconds. Red remains solid through genuine failed results; fades to zero over 0.4 seconds on panel departure. A new level clears previous panel state.
- Results panel verification checks real `LevelEndStateType::Failed`; do not mistake ordinary end-results or immediate restart for a death-results panel.
- The dedicated main-menu `SeeThrough` customization flow owns LUT/outline UI; Solo's Mods tab owns toggles and map policy. BSML scroll spacers require real RectTransform height as well as LayoutElement height on this Quest version.

### 4.8 Settings migration/defaults

Current `include/modconfig.hpp` keys (old config installation stays readable):

| Key | Default | Meaning |
| --- | --- | --- |
| `enabled` | `true` | Gameplay passthrough |
| `menu_enabled` | `false` | Main-menu passthrough |
| `allow_passthrough_on_modded_maps` | `false` | Protected-map override |
| `brightness` / `contrast` | `0` / `0` | LUT brightness/contrast |
| `outline_effect` | `false` | Static RGB outlines |
| `outline_red` / `outline_green` / `outline_blue` | `0.04` / `0.62` / `0.76` | Static outline color |
| `outline_health_flash` | `false` | Exclusive health-reactive outline |
| `color_mode` | `0` | RGB=0, HSL=1, HSV=2 |
| `rgb_red` / `rgb_green` / `rgb_blue` | `1` / `1` / `1` | RGB multipliers |
| `hsl_hue` / `hsl_saturation` / `hsl_lightness` | `0` / `1` / `0` | HSL adjustments |
| `hsv_hue` / `hsv_saturation` / `hsv_value` | `0` / `1` / `1` | HSV adjustments |

Legacy `hide_scene_objects`, `linkin_park_hud`, `debug_restore_menu_core_before_level`, old opacity/saturation controls and experimental diagnostics **are not the current feature switches**. Changing config names or mod ID requires explicit compatibility migration. The QMOD's visible name is SeeThrough but internal ID remains `transparency`.

### 4.9 Contextual boundary and optional GraphicsTweaks

- Boundary suppression is requested through OVRPlugin only when a usable passthrough underlay is active; `OVRManager.shouldBoundaryVisibilityBeSuppressed` is synchronized if that manager exists. Some Quest builds do not expose an accessible OVRManager object; a missing manager is not proof that OVRPlugin failed.
- `RequestBoundarySuppression` is rate-limited/retried, and restore is attempted before OFF, protected map transitions, scene teardown and ticker failsafe. Never leave a boundary suppression request active in normal opaque VR.
- The repatched **APK** must have the Meta-specific contextual boundary feature + permission, as documented in `README.md`:
  - `<uses-feature android:name="com.oculus.feature.CONTEXTUAL_BOUNDARYLESS_APP" />`
  - `<uses-permission android:name="com.oculus.permission.BOUNDARY_VISIBILITY" />`
- SeeThrough's QMOD **does not patch the manifest itself**. Global `com.oculus.feature.BOUNDARYLESS_APP` is a different feature and must **not** be substituted for contextual boundary support; it can cause system-wide boundary behavior that defeats intended restore testing. Whether the Meta OS honors an individual request is platform-dependent; inspect return/status and test on-device.
- Optional GraphicsTweaks integration uses a read-only C-export `SeeThrough_IsPassthroughEnabledForCurrentScene()`, implemented as atomic integer published on Unity thread, plus optional `GraphicsTweaks_OnSeeThroughPassthroughChanged(int)` resolved via `dlopen(...RTLD_NOLOAD)` / `dlsym`. Do not call Unity/IL2CPP APIs from a GLES renderer thread. GT is not a required dependency. Some older build/diagnostic notes about GT bloom/alpha were superseded; retest compatibility rather than assuming any GT version is safe.

### 4.10 FreezeGuard: why this odd implementation exists

`FreezeGuard::SetEnabled(true)` starts a detached native pthread. `MenuTicker.Update` pulses its Unity heartbeat. `StandardLevelGameplayManager.OnDestroy` arms a 7-second deadline; `EnterLevel` / `EnterMenu` cancel. On a stalled heartbeat, an external shell helper sends `SIGSTOP` then `SIGCONT` to the game's own process, intended to recover a transient compositor/scene deadlock.

**This is not ordinary error handling.** The helper runs outside the stopped process because threads inside the app cannot resume themselves after process-wide STOP. No Unity API calls from the watcher thread. Before shipping to a new OS/game version, review thread safety, process signals, shell availability and lifecycle cancellation; don't deliberately force a freeze as routine testing unless you have a recovery plan.

## 5. Build, port and release instructions

### 5.1 Rebuild existing 1.45.3 package

Prerequisites: Quest/Android build environment with QPM, PowerShell 7 (`pwsh`), CMake, Ninja, Android NDK **29.0.14206865**, compatible SDK/Unity 6 IL2CPP headers; use dependency constraints from `qpm.json`. Source uses **C++23** and the Scotland2 native loader.

```sh
qpm restore
pwsh ./scripts/build.ps1 -clean
qpm qmod manifest
pwsh ./scripts/createqmod.ps1 SeeThrough
```

Use `.github/workflows/build.yml` for the known-good reproducible path. It installs QPM/NDK, confirms target/versions/codegen, compiles `build/libtransparency.so` and debug build, regenerates the QMOD manifest, tests the QMOD ZIP and publishes **SeeThrough-1.45.3-qmod**, stripped `.so` and debug `.so` artifacts. Successful CI proves compilation and packaging **only**, not that passthrough renders correctly.

Version synchronization: `mod.json.version`, `qpm.json.info.version` and CI checks must agree. As of handoff, **the workflow explicitly asserts expected version `1.0.0`**. When porting, update this assertion rather than accidentally packaging with a stale version. Also update `mod.template.json.packageVersion` and any source/dependency assumptions.

### 5.2 Porting to the next Beat Saber update (recommended sequence)

1. **Branch from tested merged 1.0.0**, keep that QMOD and its debug symbols. Do not casually overwrite the only known-good 1.45.3 version.
2. Determine the new **actual Quest packageVersion**, not the PC version; update `mod.json` and `mod.template.json` and pin a matching **bs-cordl** major (4503 was 1.45.3). Update dependency versions only when real compatible builds exist.
3. Inspect changed IL2CPP signatures/field layouts, especially `OVRManager`, `OVRPassthroughLayer`, `OVROverlay`, `OVRPlugin`, `OVRCameraRig`, `GameplayCoreInstaller`, `EnvironmentSceneSetup`, `StandardLevelGameplayManager`, `GameEnergyCounter`, `BeatLine`, `TubeBloomPrePassLightWithId`, `ResultsViewController`, `BeatmapKey`, `TutorialController` and BSML/MetaCore/SongCore APIs. Avoid guessing enum values; the final failure detector currently compares raw **`gameState=5` / `endState=2`** and rotational characteristics (`Degree90`/`Degree360`).
4. Rebuild and run a no-passthrough baseline first. Then verify native reconstructed passthrough initialization, layer creation, direct submission, camera clears and restoration.
5. Validate **both** the menu OFF lifecycle and failed auto-restart before touching anything else. The two were in direct tension during 1.0.0 development. Don't globally keep OVRManager/native layer active to “fix” restarts; that broke menu toggles.
6. Check environment names and hierarchies in the new game/EnvInfo. Menu allowlist paths, MenuFeet metadata, HUD roots and Grid cube nesting are **1.45.3 scene observations**, not timeless APIs. Revisit tutorial and rotational-map special cases.
7. Recheck SongCore selected difficulty versus launched key, protected map classifications, MetaCore scoreboard blocking, and BeatSaver whitelist response. Network failures must remain fail-closed.
8. Validate GraphicsTweaks integration **only when installed**, and test with GT/bloom ON and OFF separately. Also verify boundary restores, including no-GT configurations and manifest variants.
9. Re-run the manual regression matrix below on real Quest hardware. Record the precise game build, mod dependencies and manifest.
10. Update README, changelog, package IDs/version constraints, source and CI checks, and publish new QMOD artifacts **only after** runtime pass. Remember `qpm.json` top-level `version` is not necessarily the QMOD version; the packaged version is `info.version` and `mod.json.version`.

### 5.3 Minimum headset regression matrix

- **Menu ON → OFF → ON → OFF** while staying in Solo/Mods view: should actually switch video feed off immediately and restore all seven decorations; no permanent underlay or black void.
- **Start with menu OFF, gameplay ON**; play then return to menu: opaque menu must be restored. Also test menu ON/gameplay OFF, both ON, both OFF and settings changes mid-session.
- **Normal gameplay success → results → menu**: no lost HUD, no stuck boundary, no stale in-level state.
- **Exact historical failure:** start a **~3-second level**, **No Fail disabled**, fail just before the end and let it **auto-restart immediately**. Check passthrough, notes, sabers, HUD and environment; no repeating `OVROverlay.TrySubmitLayer` exceptions. Check both settings after leaving the restarted level.
- **Protected maps:** Noodle/Vivify required: OFF by default, override ON activates passthrough and correctly disables score for that play, override OFF restores normal policy. Chroma suggestions and Unknown are distinct paths. Test the exact BeatSaver playlist whitelist and failure/unavailable path.
- **90°/360° maps**: original note rotation and BeatLine updates intact, no unwanted bloom ring lines; check FlyingGameHUD layout.
- **GridEnvironment, The First/DefaultEnvironment, TutorialEnvironment, Campaign and alternate managers**: scenery only removed where intended, Grid controllers work, tutorial floor/mirror/interactions remain, reloaded scenes receive a fresh bounded cleanup.
- **MenuFeet** remains correct in menu and appears without platform/build labels in passthrough gameplay; HUD panel `BG` and `Top` disappear while content remains.
- **RGB, HSL, HSV** modes and brightness/contrast on menu/gameplay; static outline colors and health flash/pulse/death/results red fade are independent/exclusive, no stale red effect on next song.
- **Boundary**: requested only with functioning feed; restored on OFF, failed map, menu transitions and game exit. Test GT present/absent and bloom ON/OFF. Do not infer boundary behavior from app-wide BOUNDARYLESS_APP alone.
- **Repeat tests in a single long process**, not just fresh boot; old bugs depended on repeated OVR create/destroy and scene transitions.

### 5.4 Diagnostic capture and interpreting the known log

Continuous Android logcat is preferred because instant restart failures can happen before a buffered dump is collected:

```sh
adb logcat -c
adb logcat -v time -s Transparency:V Unity:E OVRPlugin:W > seethrough-port-test.log
```

Broader capture for OS/OpenXR/boundary investigations:

```sh
adb logcat -c
adb logcat -v time > seethrough-port-full.log
```

Watch `LIFECYCLE`, `MAP_POLICY`, `SCORE_BLOCK`, `MENU_SCENE`, `MENU_CLEANUP`, `MENU_FEET`, `HUD_BG_TOP`, `OVR_OVERLAY_AUDIT`, `FAILED_RESTART`, `FREEZE_GUARD`, `COLOR_LUT` and `BOUNDARY_REQUEST`. Legacy probes in old docs may not exist anymore. At each failure, compare the last valid source (installer/menu), actual map eligibility and OVR layer state; don't assume one log line alone proves correct visuals.

**Confirmed #225 reference (05:38:20 on 2026-11-07):**

```text
FAILED_RESTART destroy session=8 gameState=5 endState=2 failed=1 hold=1
FAILED_RESTART enter session=9 pending=1 reuse=1 source=GameplayCoreInstaller
```

Overlay audit across this restart: **one total / one tracked / zero stray**. There were **no repeating OVROverlay.TrySubmitLayer exceptions** in the supplied #225 capture. This is **user-reported visual success + log-supported transition**, not a universal proof for every headset or future OS.

The same log contains some **non-blocking** diagnostic noise: `FPSCounterUIController.Start` and one `SetApplicationVersionText.Start` null reference, occasional “Invalid layer ID provided to destroy” OVR warnings and isolated OpenGL invalid-operation warnings. Their precise origins were not proven; avoid claiming they are harmless in every configuration, but do not destabilize the working overlay lifecycle simply to suppress them.

## 6. Final release state, constraints and advice

- **Code state:** merged to `main` as **1.0.0**. The only new change made for this handoff should be this documentation.
- **Runtime status:** owner extensively tested build #225 and reported that all tested scenarios seemed to work. The critical fail → auto-restart and normal menu OFF path both passed. Keep the precise verified test log and QMOD build reference.
- **Risks:** this is a native IL2CPP/Meta/OpenXR mod; a new Beat Saber version, Quest OS, graphics API implementation, custom map/visual mod, or manifest may change behavior. Treat future ports as new tests. An OS-dependent native layer lifetime bug is much worse than a missing cosmetic feature.
- **Historical notes are not requirements.** Many alpha/RC docs record failures or removed probes. For runtime behavior use `main`; for change chronology use commit history; for upstream origin use the original 0.1.0 release.
- **No maintenance commitment:** the project is being handed over, not abandoned without documentation. If another maintainer takes over, favor narrow changes, preserved score safety, reversible cleanup and repeatable headset regression tests rather than broad refactors.
- **Credit:** retain original Transparency author LazyCoder744 and MIT license, and preserve contributors/third-party notices according to their licenses.

**Suggested first action for a new maintainer:** clone `main`, read `src/main.cpp` in order **`EffectShouldRun → SetPassthroughVisible → DisableEffect → EnterLevel/ExitLevel/EnterMenu → StandardLevelGameplayManager_OnDestroy`**, build exactly 1.0.0, and reproduce the #225 menu/restart pass before attempting a new Beat Saber port.

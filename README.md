# Transparency — Quest 1.45.3 baseline

Port of LazyCoder744's Transparency, targeting **Beat Saber Quest `1.45.3_30054`**. Based on the previously confirmed-working 1.45.3 baseline, with experimental environment deactivation and Linkin Park HUD layout options.

## Experimental environment cleanup (v0.2.1)

Based on the **47 scene hierarchies in EnvInfo 0.12.8**. This build keeps the previously working 1.45.3 passthrough, camera handling and GitHub Actions workflow.

With passthrough enabled in a level, it waits three gameplay updates after scene setup, then finds the `Environment` transform by the presence of its immediate HUD child. It **deactivates decorative top-level environment objects**, including PlayersPlace, scenery, lasers and most lighting/particle controllers, rather than merely hiding their renderers. Unity's `GameObject.SetActive(false)` affects components under the object and can change gameplay behavior, so this is experimental. It retains HUD roots and a small set of setup/infrastructure objects: `SceneSetup`, `DecoratorContext`, `LightWithIdManager`, `FakeMirrorSettings`, `FakeMirrorObjectsInstaller`, and `ShaderWarmup`. The old global `Renderer` name-filtering method has been **fully removed**. Objects outside the located `Environment` root are not automatically hidden; a missing HUD/root triggers a warning instead of reverting to global renderer filtering. It doesn't delete objects.

The HUD layout comes specifically from **`EnvInfo_0.12.8/LinkinParkEnvironment.json`**, NOT LinkinPark2. Named HUD children (energy, left/right, combo, score, multiplier and progress) are moved to LinkinPark local positions, and existing rotations/scales are preserved. This supports BasicGameHUD, NarrowGameHUD, and special wrapper names. **Glass Desert is a 360 environment and its unique `FlyingGameHUD` is explicitly excluded from Linkin Park offsets**; its HUD root and all HUD children keep their original local positions. Environment cleanup still applies in Glass Desert (if enabled).

Two new switches are under the gameplay setup controls:

- `Remove Environment Objects` / `hide_scene_objects` (default **true**). Turning it off restores the deactivated scene objects. This is now the **only** environment-hiding method: when disabled, the mod does not automatically hide scenery.
- `Linkin Park HUD Positions` / `linkin_park_hud` (default **true**). Turning it off restores saved local positions.

The original local positions and active state are restored when passthrough is switched off or gameplay exits. No new native hook types were added. Log messages use `transparency` / `Environment cleanup`.

**Not yet compile-tested** in this environment: this is intended for the next GitHub Actions build. Test the menu, note spawning, pause/resume, and all gameplay variants. If deactivating an environment manager causes issues, turn off Remove Environment Objects and send the log.

Reference data: `docs/LinkinPark-HUD-reference.json` and `docs/HUD-coverage-report.json`.

## Build

Requires QPM, PowerShell (`pwsh`), Ninja, CMake, and Android NDK 29. QPM can install/select the NDK from `qpm.json`.

```sh
qpm restore
pwsh ./scripts/build.ps1 -clean
qpm qmod manifest
pwsh ./scripts/createqmod.ps1 Transparency
```

The resulting package is `Transparency.qmod`. Source-level changes for 1.45.3 include BS-Hook 9 API migration, config-utils 3, Unity 6 definitions and the matching `bs-cordl` 4503 headers. Configuration values retain the original JSON keys.

## GitHub Actions

`.github/workflows/build.yml` runs on every branch push, pull request and manual dispatch. After pushing this project to GitHub, open **Actions → Transparency Quest 1.45.3 build**. If the build passes, download the QMOD from its artifacts. Debug and stripped libraries are provided separately.

**Status:** The earlier v0.2.0 baseline was confirmed by the user to build and launch. The new v0.2.1 environment/HUD changes have not been built or tested here; GitHub Actions remains the compilation check.

## Quest permissions

As in the original mod, allow passthrough headset-camera access through MBF/QuestPatcher and repatch Beat Saber before testing. The `Passthrough Environment` switch is in gameplay setup.

## Credits

Original Transparency by [Lazycoder744](https://github.com/Lazycoder744/Transparency). This work preserves the project's original license and credits.

## Removal of the legacy renderer filter

The original Lazycoder744 Transparency mod used `FindObjectsOfType<Renderer*>(true)`, a gameplay-component keep-list and name-token checks, then `renderer->set_enabled(false)` and a stored renderer list for restoration. This globally scanned/render-filtered loaded objects, independent of environment ownership. This code path, its helpers and its restore path are removed in this iteration. `MakeCameraClearsTransparent()` and `RestoreCameraClears()` are **preserved** because they control passthrough clearing, not environment removal.

The new approach uses `Environment` root discovery by HUD child and `GameObject::SetActive(false)` for unprotected *direct* environment children. HUD roots, `SceneSetup`, `DecoratorContext`, `LightWithIdManager`, `FakeMirrorSettings`, `FakeMirrorObjectsInstaller`, and `ShaderWarmup` stay active for compatibility. It is intentionally reversible, restoring the original local HUD positions and reactivating disabled objects on exit or toggle-off. No removal is attempted if the environment root cannot be located: check the `Transparency` log. This avoids blindly disabling gameplay and non-environment renderers, but does not guarantee a literal empty void on every environment until tested.

The original **LinkinParkEnvironment** HUD offsets remain enabled by default across supported environments. **GlassDesertEnvironment's `FlyingGameHUD` remains excluded** from the HUD override.

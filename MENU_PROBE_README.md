# Transparency 0.2.4 - Quest 1.45.3 menu cleanup test

Based on the v0.2.3 Menu Probe source (preserves the existing overlay lifecycle,
OVR CreateLayer/SubmitLayer, `MENU_PROBE` and Unity diagnostics).

- Gameplay passthrough remains ON by default. Main Menu Passthrough remains OFF by default.
- ONLY while Main Menu Passthrough is ON, disable these exact menu paths:
  - `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/MenuFogRing`
  - `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BackgroundGradient`
  - `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BasicMenuGround`
  - `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/Notes`
  - `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/PileOfNotes`
  - `Wrapper/MenuEnvironmentCore`
  - `Wrapper/MenuCore/Origin/MenuMainCamera/DustPS`
- Does NOT touch `Logo`, `GlowLines`, fireworks, avatar objects, BSML, SiraUtil, or arbitrary renderers.
- Saves and restores activeSelf=true objects on disabling menu passthrough.
- **Debug: Restore Menu Core Before Level** (default ON) restores MenuEnvironmentCore on entering gameplay. Turn OFF to test keeping it disabled through level startup; it will be restored on exit (or disabling passthrough).
- All `MENU_PROBE` geometry logging and OVR overlay diagnostics from v0.2.3 retained.
- Missing paths are logged, not substituted with broad name matching.

Build with GitHub Actions workflow `.github/workflows/build.yml`. CI builds and packages `Transparency.qmod`.
Local Android NDK/QPM dependencies are required for building locally.

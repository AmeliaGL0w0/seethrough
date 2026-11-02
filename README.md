# SeeThrough — Quest 1.45.3

## 0.4.0 release candidate

The `seethrough-v0.4.0-rc1` branch consolidates the full alpha1–alpha5
development history at package version **0.4.0-rc.1**. It includes protected-map
score policy, 90°/360° BeatLine cleanup, safe GridEnvironment cube/bloom
suppression, deferred song-finish cleanup, and a redesigned Mods-tab color LUT
UI (RGB/HSL/HSV and brightness/contrast).

**RC1 needs on-device regression testing.** The manual matrix, including the
7-second freeze guard log review instead of forced freeze reproduction, is at
[`docs/0.4.0-rc1-regression.md`](docs/0.4.0-rc1-regression.md).
The GitHub Actions build checks compilation and QMOD packaging only.

A Passthrough mod for the Quest Standalone version. Let's you toggle passthrough in the main menu and gameplay

## Menu lifecycle and delayed overlay retry

The previous version only entered the menu when
`MainMenuViewController::DidActivate` fired (the Solo / Multiplayer /
Party / Campaign main view). The settings tab is reached through other UI
views in the **MainMenu Unity scene**, so view activation alone is not enough.

A persistent, lightweight Unity `MenuTicker` is created on first menu
activation or when the Main Menu Passthrough switch is changed. It checks
for the verified `Wrapper/MenuEnvironmentManager` menu hierarchy, and keeps
trying to create the OVR layer while the compositor reports layer ID zero.
When ready, it
submits the underlay every menu frame (as gameplay already does).
It stops doing this during gameplay or when menu passthrough is disabled.

**Menu scenery cleanup is only enabled when Main Menu Passthrough is ON.**
Exactly these seven objects are targeted (hierarchy paths are matched):

- `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/MenuFogRing`
- `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BackgroundGradient`
- `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BasicMenuGround`
- `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/Notes`
- `Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/PileOfNotes`
- `Wrapper/MenuEnvironmentCore`
- `Wrapper/MenuCore/Origin/MenuMainCamera/DustPS`

The logo, GlowLines, fireworks, avatar objects, BSML / SiraUtil, menu UI
and other renderers are not touched. Deactivated objects are restored
to their original active state on disable / transition. The previous
`MENU_PROBE` and OVROverlay diagnostics are retained under the
`Transparency` log tag for compatibility with existing ADB commands.

## Gameplay environment cleanup

SeeThrough hides gameplay scenery using the existing EnvInfo/HUD-root logic,
while preserving gameplay systems, notes, sabers, and HUD. Some environments,
including **The First** (`DefaultEnvironment`), spawn animated rings outside
the usual `Environment` hierarchy. SeeThrough now detects the actual
`TrackLaneRing` components, hides their objects and periodically rescans
for rings created or reactivated after initialization.

The existing **Restore Menu Core Before Level** debug behavior is now
**permanently enabled**: all originally active menu decorations, including
`MenuEnvironmentCore`, are restored before starting a level. The debug
toggle has been removed; old `debug_restore_menu_core_before_level`
settings are ignored. The separate Gameplay and Main Menu Passthrough options
remain unchanged.

Disabled gameplay objects are restored when leaving gameplay or switching
the relevant option off. `TRACK_RING_SCAN` logs report ring counts and
`TRACK_RING path=` entries sample runtime object names. The Quest test
confirmed 45 `TrackLaneRing` objects detected and deactivated on The First.

Campaign-specific transitions are still experimental and lower priority.

## Known limitation

Passthrough can make existing UI appear keyed-out. That compositing / alpha
issue is outside this mod's current scope, pending a GraphicsTweaks fix.

## Building

Run `.github/workflows/build.yml`. The workflow packages
`SeeThrough.qmod` and publishes the QMOD plus release/debug native libraries.
The Android NDK and QPM dependencies are required for local builds.

## Credits

Original Transparency mod by LazyCoder744. Original LICENSE preserved.

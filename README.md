# SeeThrough — Quest 1.45.3

A Passthrough mod for the Quest Standalone version. Let's you toggle passthrough in the main menu and gameplay

## v0.2.7: menu lifecycle / delayed overlay retry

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

## Gameplay: dynamically spawned environment rings

EnvInfo 0.12.8 shows that **The First** (`DefaultEnvironment`) spawns
`SmallTrackLaneRing(Clone)` and `BigTrackLaneRing(Clone)` directly under
`GameCore`, outside the normal `Environment` hierarchy. Some other vanilla
environments do the same with differently named rings.

Gameplay cleanup now also disables only those documented top-level
`GameCore` environment ring clone names. HUD, notes, controllers and other
GameCore objects remain untouched. Disabled rings are restored with the other
tracked scene objects when gameplay passthrough ends. Logs use
`GAMECORE_RING_CLEANUP` under the legacy `Transparency` tag.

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

## v0.2.7: runtime TrackLaneRing cleanup

The first name-based ring cleanup did not report disabling any ring objects in the
Quest log. SeeThrough now finds the actual `TrackLaneRing` components, not only
specific GameCore clone names, and deactivates their GameObjects. It checks
periodically during gameplay because the ring prefabs can appear after the
initial environment installer pass. It never disables the ring manager itself.

The cleanup remains gameplay-only, reversible, and does not traverse or hide
unrelated GameCore objects. Logcat diagnostics: `TRACK_RING_SCAN` summarizes
component matches and deactivations, while `TRACK_RING path=` logs a limited
number of runtime parent/name examples. Even a zero-match scan is logged.

If the visible geometry persists while `TRACK_RING_SCAN detected=0`, the
remaining geometry probably uses another component type or our scanner is
missing the instantiated objects, requiring a fresh Quest hierarchy probe.

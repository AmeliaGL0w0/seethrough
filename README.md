# SeeThrough — Quest Beat Saber 1.45.3 (v0.2.5)

SeeThrough adds passthrough to Beat Saber gameplay and menus. It is based on
**Transparency**, originally by **LazyCoder744**.

This is an experimental Quest 3 port for `1.45.3_30054` (bs-cordl 4503).

## Options

The in-game **SeeThrough** gameplay setup tab has:

- **Gameplay Passthrough** (`enabled`, default true): EnvInfo-based
  environment cleanup and existing LinkinPark HUD adjustments, with the
  Glass Desert exclusion retained.
- **Main Menu Passthrough** (`menu_enabled`, default false): opt-in menu
  passthrough; only seven confirmed scenery nodes are disabled.
- **Debug: Restore Menu Core Before Level** (default true): when false,
  `MenuEnvironmentCore` can remain disabled through gameplay startup,
  and is restored when leaving gameplay.

The camera opacity, brightness, contrast and saturation settings remain
available. Original config keys and the **internal mod ID `transparency`**
are intentionally preserved to avoid losing existing settings or requiring
an uninstall. The native library remains `libtransparency.so`.

## v0.2.5: menu lifecycle / delayed overlay retry

The previous version only entered the menu when
`MainMenuViewController::DidActivate` fired (the Solo / Multiplayer /
Party / Campaign main view). The settings tab is reached through other UI
views in the **MainMenu Unity scene**, so view activation alone is not enough.

A persistent, lightweight Unity `MenuTicker` is created on first menu
activation or when the Main Menu Passthrough switch is changed. It checks
whether the `MainMenu` Unity scene is loaded, and keeps trying to create
the OVR layer while the compositor reports layer ID zero. When ready, it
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

## Known limitation

Passthrough can make existing UI appear keyed-out. That compositing / alpha
issue is outside this mod's current scope, pending a GraphicsTweaks fix.

## Building

Run `.github/workflows/build.yml`. The workflow packages
`SeeThrough.qmod` and publishes the QMOD plus release/debug native libraries.
The Android NDK and QPM dependencies are required for local builds.

## Credits

Original Transparency mod by LazyCoder744. Original LICENSE preserved.

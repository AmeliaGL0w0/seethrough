# SeeThrough — Quest 1.45.3

A Passthrough mod for the Quest Standalone version. Let's you toggle passthrough in the main menu and gameplay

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

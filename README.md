# Transparency — Quest 1.45.3 (v0.2.3 menu passthrough prototype)

This revision extends the **Quest-tested v0.2.2** gameplay environment cleanup with two independent persisted toggles:

- **Gameplay Passthrough** (`enabled`, default `true`) — existing EnvInfo-based environment cleanup and original LinkinPark HUD offsets; Glass Desert HUD exception preserved.
- **Main Menu Passthrough** (`menu_enabled`, default `false`) — opt-in for experimental menu rendering; camera clear settings are only modified for eligible non-UI cameras.

Both switches appear in the Transparency gameplay-setup tab, alongside existing camera style sliders. Turning either off only affects its own scene category. Switching into gameplay temporarily restores menu objects/camera states before applying gameplay passthrough; returning to the menu is handled by `MainMenuViewController::DidActivate`. No global renderer filter is present.

## Menu visual cleanup: intentionally cautious

EnvInfo 0.12.8 has **no menu hierarchy**. The code avoids disabling entire menu root objects or broad renderer sets. Only precise decorative object names (`Floor`, `MenuFloor`, `FloatingNotes`, `FlyingNotes`, etc.) can be disabled while a menu view is active. Ancestors associated with UI panels, logos, controllers, buttons, and screens are protected, and disabled objects are reactivated on toggle-off or scene change. Unmatched names containing `floor`, `floating`, etc. are logged as `Menu cleanup candidate NOT touched:` so we can refine the exact names after testing.

**IMPORTANT:** This menu removal allowlist and the `MainMenuViewController` hook have **not been tested on 1.45.3**. Floor/note objects with unexpected names or created later may still show. The option defaults **off** for this reason. Preserve a known-working v0.2.2 QMOD for rollback. If you test, collect `Transparency` logs from opening the menu and toggling the new menu option, particularly the menu cleanup diagnostics. Menu cleanup is only invoked from menu activation and the menu setting toggle, never from GL/overlay callbacks. This may require follow-up changes after identifying 1.45.3's real menu hierarchy.

## Build

Same `.github/workflows/build.yml` as v0.2.2: it compiles on push and PR, packages the `.qmod`, and uploads libraries. The project still targets `1.45.3_30054` / bs-cordl 4503.

## Credits

Original mod by Lazycoder744. Original LICENSE preserved.

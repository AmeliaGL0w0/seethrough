# SeeThrough 1.0.0 — Beat Saber Quest 1.45.3

SeeThrough brings real-world passthrough into native Quest Beat Saber
(**1.45.3_30054**), based on the original Transparency mod by LazyCoder744.

## Features

- Separate **Gameplay Passthrough** and **Main Menu Passthrough** toggles under
  Solo → Mods → SeeThrough.
- Main Menu → Mods → **SeeThrough Customization**: independent RGB/HSL/HSV feed
  controls, brightness, contrast, and configurable RGB edge outlines.
- Optional **Outline flash on health loss**, mutually exclusive with static RGB
  outlines. A miss/energy loss flashes red, low energy pulses red, and zero
  energy ramps red to maximum. Failed-results outlines hold red and fade away
  on leaving the results view.
- Safe map policy: maps requiring incompatible visual mods are protected by
  default; an explicitly named override is available, with score protection
  for required-mod maps and an exact-hash BeatSaver playlist whitelist.
- Environment/HUD cleanup preserves gameplay systems, player controllers,
  and protected modded-map visuals. Includes menu decorations and MenuFeet
  preservation; the gameplay MenuFeet copy omits build/version metadata.
- Contextual Quest boundary suppression **only when the passthrough underlay
  is active**, with restoration when the effect stops.
- Optional integration notification for GraphicsTweaks when SeeThrough's
  scene-specific passthrough state changes.

## Quest manifest requirements

For contextual boundary switching, the repatched Beat Saber APK must include
both:

```xml
<uses-feature android:name="com.oculus.feature.CONTEXTUAL_BOUNDARYLESS_APP" />
<uses-permission android:name="com.oculus.permission.BOUNDARY_VISIBILITY" />
```

Do **not** replace the contextual feature with the permanent
`com.oculus.feature.BOUNDARYLESS_APP` feature, which is incompatible with
contextual visibility switching. These entries are part of the APK manifest,
not SeeThrough's QMOD manifest. Without the permission, Meta's OpenXR runtime
may omit `XR_META_boundary_visibility`.

## Building

Build with `.github/workflows/build.yml`, which packages `SeeThrough.qmod`
and publishes stripped/debug native libraries. Local builds require the
QPM CLI, Android NDK from `qpm.json`, and restored Quest dependencies.

## Credits

Based on [Transparency](https://github.com/Lazycoder744/Transparency) by
LazyCoder744. Original license retained.

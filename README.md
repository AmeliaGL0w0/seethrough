# AI disclousure

This project is basically **100%** generated with AI, both the initial mod and this fork. I wasted a whole week with ChatGPT trying to race until my free Plus subscription expired to get the most out of it, and I'm definitely ashamed of wasting all this time. The entire reason this exists is that I just wanted to build the old Transparency mod for 1.45.3, noticed that bloom makes passthrough black, and after going through hell and back and forth with ChatGPT, I decided "eh, why not, if I'm already vibing this might as well go all the way". I won't provide any further support on this, but if someone wants to maintain this or rewrite with actually readable code, feel free to fork this.

# SeeThrough

SeeThrough brings real-world passthrough into native Quest Beat Saber
(**1.47.0_38915**), based on the original Transparency mod by LazyCoder744.

**SeeThrough 1.0.1 requires GraphicsTweaks 0.2.3** (QMOD ID
`graphicstweaks`, range `^0.2.3`). Install the matching local
`GraphicsTweaks.qmod` before `SeeThrough.qmod` while the new GT release
is unpublished. This mod keeps the `transparency` ID and settings.

SeeThrough controls the passthrough layer. GraphicsTweaks adjusts alpha
for the visible layer with bloom on or off, including when restored bloom
shaders are enabled. Gameplay passthrough defaults to on and menu
passthrough defaults to off.

## Features

- Separate **Gameplay Passthrough** and **Main Menu Passthrough** toggles under
  Solo → Mods → SeeThrough.
- **SeeThrough Customization**: independent RGB/HSL/HSV feed controls,
  brightness, contrast, and configurable RGB edge outlines.
- Optional **Outline flash on health loss**, mutually exclusive with static RGB
  outlines. A miss/energy loss flashes red, low energy pulses red, and zero
  energy ramps red to maximum. Failed menu screen outlines hold red and fade
  away on leaving the results view.
- Passthrough defaults to off for difficulties requiring Chroma, Noodle
  Extensions or Vivify, suggesting Chroma, or missing verified metadata.
  Overriding a required mod disables score submission for that play.
  The [100 lane playlist](https://beatsaver.com/playlists/1001998) provides
  exceptions by exact map hash.

## Quest manifest requirements

Repatch the Beat Saber APK with all three entries below. On Quest 3,
OpenXR skips `XR_FB_passthrough` when the `PASSTHROUGH` feature is missing,
even if Android grants `BOUNDARY_VISIBILITY`. The other two entries allow
SeeThrough to request that Quest hide the boundary while the passthrough
layer is active.

```xml
<uses-feature android:name="com.oculus.feature.PASSTHROUGH" />
<uses-feature android:name="com.oculus.feature.CONTEXTUAL_BOUNDARYLESS_APP" />
<uses-permission android:name="com.oculus.permission.BOUNDARY_VISIBILITY" />
```

## Maintainer handoff

For the complete history from the original **Transparency 0.1.0** through **SeeThrough 1.0.0**, architecture, regression lessons, build guidance and next-version porting checklist, see [the maintainer handoff](docs/MAINTAINER_HANDOFF_1.0.0.md).

## Building

Use QPM2, Ninja and Android NDK 30. To build against a local checkout,
build GraphicsTweaks first and export its matching QPKG. Run the following
from the SeeThrough repository with the other 1.47 dependencies available.

```sh
qpm2 install --path ../GraphicsTweaks-Passthrough/graphicstweaks.qpkg
qpm2 restore --update
qpm2 ndk resolve
qpm2 s qmod
python3 tests/verify_package.py ../GraphicsTweaks-Passthrough/GraphicsTweaks.qmod
```

The package test checks the native link, the callback and the required
QMOD dependencies. Passing the GT QMOD also compares its library with
the one used to link SeeThrough. Clean CI builds require the matching
GraphicsTweaks QPKG to be available from the registry.

## Credits

Based on [Transparency](https://github.com/Lazycoder744/Transparency) by
LazyCoder744. Original license retained.

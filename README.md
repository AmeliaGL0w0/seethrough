# AI disclousure

The code is basically **100%** generated with AI, both the initial mod and this fork. I wasted a whole week with ChatGPT trying to race until my free Plus subscription expired to get the most out of it, and I'm definitely ashamed of wasting all this time. The entire reason this exists is that I just wanted to build the old Transparency mod for 1.45.3, noticed that bloom makes passthrough black, and after going through hell and back and forth with ChatGPT, I decided "eh, why not, if I'm already vibing this might as well go all the way". I won't provide any further support on this, but if someone wants to maintain this or rewrite with actually readable code, feel free to fork this.
THE MOD'S ARTWORK IS MADE BY ME, NO GENAI USED FOR THAT

# SeeThrough

SeeThrough brings real-world passthrough into native Quest Beat Saber
(**1.47.0_38915**), based on the original Transparency mod by LazyCoder744.
<img width="1600" height="900" alt="st" src="https://github.com/user-attachments/assets/3ff984d5-8b0f-4172-bf5b-da2fe70f9afc" />

**SeeThrough 1.0.1 requires GraphicsTweaks 0.2.3** (QMOD ID
`graphicstweaks`, range `^0.2.3`). Install
[GraphicsTweaks.qmod](https://github.com/FrozenAlex/GraphicsTweaks/releases/download/v0.2.3/GraphicsTweaks.qmod)
before `SeeThrough.qmod`. This mod keeps the `transparency` ID and settings.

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

## Passthrough permissions

In order for passthrough to be accessible to the game, you need to enable **"Passthrough to headset cameras"** permission on MBF. This also allows the mod to toggle the boundary off or on, depending on whether passthrough is on or off

<img width="735" height="1183" alt="mbf" src="https://github.com/user-attachments/assets/06c69524-0fc4-4f1b-9215-72c2e5d0fa64" />

## Maintainer handoff

For the complete history from the original **Transparency 0.1.0** through **SeeThrough 1.0.0**, architecture, regression lessons, build guidance and next-version porting checklist, see [the maintainer handoff](docs/MAINTAINER_HANDOFF_1.0.0.md).

## Building

Use QPM2, Ninja and Android NDK 30. Run these commands from the SeeThrough
repository to restore the published packages in `qpm2.shared.json` and build.

```sh
qpm2 ndk resolve
qpm2 restore
qpm2 s qmod
python3 tests/verify_package.py
```

The package test checks the native link, the callback and the required
QMOD dependencies. Pass the path to the released `GraphicsTweaks.qmod` to
`tests/verify_package.py` to compare its library with the one used to link
SeeThrough.

## Credits

Based on [Transparency](https://github.com/Lazycoder744/Transparency) by
LazyCoder744. Original license retained.

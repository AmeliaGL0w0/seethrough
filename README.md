# AI disclousure

This project is basically **100%** generated with AI, both the initial mod and this fork. I wasted a whole week with ChatGPT trying to race until my free Plus subscription expired to get the most out of it, and I'm definitely ashamed of wasting all this time. The entire reason this exists is that I just wanted to build the old Transparency mod for 1.45.3, noticed that bloom makes passthrough black, and after going through hell and back and forth with ChatGPT, I decided "eh, why not, if I'm already vibing this might as well go all the way". I won't provide any further support on this, but if someone wants to maintain this or rewrite with actually readable code, feel free to fork this.

# SeeThrough

SeeThrough brings real-world passthrough into native Quest Beat Saber
(**1.45.3_30054**), based on the original Transparency mod by LazyCoder744.

## Features

- Separate **Gameplay Passthrough** and **Main Menu Passthrough** toggles under
  Solo → Mods → SeeThrough.
- **SeeThrough Customization**: independent RGB/HSL/HSV feed controls,
  brightness, contrast, and configurable RGB edge outlines.
- Optional **Outline flash on health loss**, mutually exclusive with static RGB
  outlines. A miss/energy loss flashes red, low energy pulses red, and zero
  energy ramps red to maximum. Failed menu screen outlines hold red and fade
  away on leaving the results view.
- Safe map policy: maps requiring Chroma, Noodle or Vivify are protected by
  default; an explicitly named override is available, but it disables score
  submission if you turn it on (exception: 100 lane maps from [this](https://beatsaver.com/playlists/1001998) playlist)
- **No boundary when passthrough is enabled**

## Passthrough permissions

In order for passthrough to be accessible to the game, you need to enable **"Passthrough to headset cameras"** permission on MBF. This also allows the mod to toggle the boundary off or on, depending on whether passthrough is on or off

<img width="735" height="1183" alt="mbf" src="https://github.com/user-attachments/assets/06c69524-0fc4-4f1b-9215-72c2e5d0fa64" />

## Maintainer handoff

For the complete history from the original **Transparency 0.1.0** through **SeeThrough 1.0.0**, architecture, regression lessons, build guidance and next-version porting checklist, see [the maintainer handoff](docs/MAINTAINER_HANDOFF_1.0.0.md).

## Building

Build with `.github/workflows/build.yml`, which packages `SeeThrough.qmod`
and publishes stripped/debug native libraries. Local builds require the
QPM CLI, Android NDK from `qpm.json`, and restored Quest dependencies.

## Credits

Based on [Transparency](https://github.com/Lazycoder744/Transparency) by
LazyCoder744. Original license retained.

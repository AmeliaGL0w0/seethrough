#pragma once
#include "GlobalNamespace/OVRPassthroughLayer.hpp"

namespace SeeThroughColor {
enum class Mode : int { RGB = 0, HSL = 1, HSV = 2 };
struct Settings {
  Mode mode = Mode::RGB;
  float rgbRed = 1.0f, rgbGreen = 1.0f, rgbBlue = 1.0f;
  float hslHue = 0.0f, hslSaturation = 1.0f, hslLightness = 0.0f;
  float hsvHue = 0.0f, hsvSaturation = 1.0f, hsvValue = 1.0f;
  float brightness = 0.0f, contrast = 0.0f;
};
void SetSettings(Settings const& settings);
void Apply(::GlobalNamespace::OVRPassthroughLayer* layer);
}  // namespace SeeThroughColor

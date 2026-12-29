#include "color_lut.hpp"

#include "GlobalNamespace/OVRPassthroughColorLut.hpp"
#include "GlobalNamespace/OVROverlay.hpp"
#include "UnityEngine/Color.hpp"
#include "beatsaber-hook/types.hpp"
#include "beatsaber-hook/safeptr.hpp"

#include <android/log.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kLutSide = 16;
constexpr int kLutSize = kLutSide * kLutSide * kLutSide;
SeeThroughColor::Settings settings;
bool dirty = true;
int lutUpdates = 0;
// Reapply after Unity replaces the layer or OVR recreates its overlay.
// Keep only their identities across frames and scene changes.
int appliedLayerInstance = 0;
int appliedOverlayInstance = 0;
int appliedOverlayId = -1;
// GC-rooted across scene transitions. The Unity OVR layer also holds this
// object while the LUT style is active.
safe_ptr<::GlobalNamespace::OVRPassthroughColorLut*> colorLut;

float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float WrapHue(float h) {
  h -= std::floor(h);
  return h;
}

struct Rgb { float r, g, b; };
struct Polar { float h, s, third; };

Polar ToHsv(Rgb c) {
  float hi = std::max({c.r, c.g, c.b});
  float lo = std::min({c.r, c.g, c.b});
  float chroma = hi - lo;
  float hue = 0.0f;
  if (chroma > 1.0e-6f) {
    if (hi == c.r) hue = (c.g - c.b) / chroma;
    else if (hi == c.g) hue = (c.b - c.r) / chroma + 2.0f;
    else hue = (c.r - c.g) / chroma + 4.0f;
    hue = WrapHue(hue / 6.0f);
  }
  return {hue, hi > 0.0f ? chroma / hi : 0.0f, hi};
}

Polar ToHsl(Rgb c) {
  Polar hsv = ToHsv(c);
  const float maxv = std::max({c.r, c.g, c.b});
  const float minv = std::min({c.r, c.g, c.b});
  float light = (maxv + minv) * 0.5f;
  float chroma = maxv - minv;
  float saturation = chroma > 0.0f ? chroma / (1.0f - std::abs(2.0f * light - 1.0f)) : 0.0f;
  return {hsv.h, saturation, light};
}

Rgb FromHsv(Polar p) {
  const float h = WrapHue(p.h) * 6.0f;
  const float chroma = p.third * p.s;
  const float x = chroma * (1.0f - std::abs(std::fmod(h, 2.0f) - 1.0f));
  const float m = p.third - chroma;
  Rgb c{};
  if (h < 1) c = {chroma, x, 0};
  else if (h < 2) c = {x, chroma, 0};
  else if (h < 3) c = {0, chroma, x};
  else if (h < 4) c = {0, x, chroma};
  else if (h < 5) c = {x, 0, chroma};
  else c = {chroma, 0, x};
  return {c.r + m, c.g + m, c.b + m};
}

Rgb FromHsl(Polar p) {
  const float l = Clamp01(p.third);
  const float chroma = (1.0f - std::abs(2.0f * l - 1.0f)) * Clamp01(p.s);
  const float h = WrapHue(p.h) * 6.0f;
  const float x = chroma * (1.0f - std::abs(std::fmod(h, 2.0f) - 1.0f));
  const float m = l - chroma * 0.5f;
  Rgb c{};
  if (h < 1) c = {chroma, x, 0};
  else if (h < 2) c = {x, chroma, 0};
  else if (h < 3) c = {0, chroma, x};
  else if (h < 4) c = {0, x, chroma};
  else if (h < 5) c = {x, 0, chroma};
  else c = {chroma, 0, x};
  return {c.r + m, c.g + m, c.b + m};
}

Rgb Transform(Rgb rgb) {
  switch (settings.mode) {
  case SeeThroughColor::Mode::RGB:
    rgb.r *= settings.rgbRed;
    rgb.g *= settings.rgbGreen;
    rgb.b *= settings.rgbBlue;
    break;
  case SeeThroughColor::Mode::HSL: {
    Polar hsl = ToHsl(rgb);
    hsl.h = WrapHue(hsl.h + settings.hslHue / 360.0f);
    hsl.s = Clamp01(hsl.s * settings.hslSaturation);
    hsl.third = Clamp01(hsl.third + settings.hslLightness);
    rgb = FromHsl(hsl);
    break;
  }
  case SeeThroughColor::Mode::HSV: {
    Polar hsv = ToHsv(rgb);
    hsv.h = WrapHue(hsv.h + settings.hsvHue / 360.0f);
    hsv.s = Clamp01(hsv.s * settings.hsvSaturation);
    hsv.third = Clamp01(hsv.third * settings.hsvValue);
    rgb = FromHsv(hsv);
    break;
  }
  }
  float contrast = std::clamp(1.0f + settings.contrast, 0.0f, 2.0f);
  auto bc = [contrast](float v) { return Clamp01((v - 0.5f) * contrast + 0.5f + settings.brightness); };
  return {bc(rgb.r), bc(rgb.g), bc(rgb.b)};
}

::ArrayW<::UnityEngine::Color> BuildColors() {
  // Meta color LUT uses R as the fastest-changing component.
  ::ArrayW<::UnityEngine::Color> colors(kLutSize);
  for (int b = 0; b < kLutSide; ++b) {
    for (int g = 0; g < kLutSide; ++g) {
      for (int r = 0; r < kLutSide; ++r) {
        Rgb out = Transform({float(r) / 15.0f, float(g) / 15.0f, float(b) / 15.0f});
        colors[(b * kLutSide + g) * kLutSide + r] = {out.r, out.g, out.b, 1.0f};
      }
    }
  }
  return colors;
}
}  // namespace

namespace SeeThroughColor {
void SetSettings(Settings const& incoming) {
  // BSML slider events can repeatedly report the same value while the user
  // drags or when a settings view refreshes. Never rebuild/upload an unchanged
  // LUT just because the callback ran again.
  const auto same = [](float a, float b) { return std::abs(a - b) < 0.0001f; };
  if (settings.mode == incoming.mode &&
      same(settings.rgbRed, incoming.rgbRed) &&
      same(settings.rgbGreen, incoming.rgbGreen) &&
      same(settings.rgbBlue, incoming.rgbBlue) &&
      same(settings.hslHue, incoming.hslHue) &&
      same(settings.hslSaturation, incoming.hslSaturation) &&
      same(settings.hslLightness, incoming.hslLightness) &&
      same(settings.hsvHue, incoming.hsvHue) &&
      same(settings.hsvSaturation, incoming.hsvSaturation) &&
      same(settings.hsvValue, incoming.hsvValue) &&
      same(settings.brightness, incoming.brightness) &&
      same(settings.contrast, incoming.contrast))
    return;
  settings = incoming;
  dirty = true;
}

void Apply(::GlobalNamespace::OVRPassthroughLayer* layer) {
  if (!layer) return;
  // Always force an opaque passthrough camera; do not expose an opacity slider.
  layer->set_textureOpacity(1.0f);
  auto overlay = layer->__cordl_internal_get_passthroughOverlay();
  const int layerInstance = layer->GetInstanceID();
  const int overlayInstance = overlay ? overlay->GetInstanceID() : 0;
  const int overlayId = overlay ? overlay->get_layerId() : -1;
  if (!dirty && colorLut && appliedLayerInstance == layerInstance &&
      appliedOverlayInstance == overlayInstance && appliedOverlayId == overlayId)
    return;

  try {
    if (dirty || !colorLut) {
      auto colors = BuildColors();
      if (colorLut) colorLut->UpdateFrom(colors);
      else colorLut.emplace(::GlobalNamespace::OVRPassthroughColorLut::New_ctor(
          colors, ::GlobalNamespace::OVRPassthroughColorLut_ColorChannels::Rgb));
    }
    if (!colorLut) return;
    layer->SetColorLut(colorLut.ptr(), 1.0f);
    layer->SetStyleDirty();
    appliedLayerInstance = layerInstance;
    appliedOverlayInstance = overlayInstance;
    appliedOverlayId = overlayId;
    dirty = false;
    ++lutUpdates;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
        "COLOR_LUT applied mode=%d overlayId=%d updates=%d brightness=%.2f contrast=%.2f",
        static_cast<int>(settings.mode), overlayId, lutUpdates, settings.brightness, settings.contrast);
  } catch (...) {
    // Keep dirty so the layer can retry when OVR becomes initialized.
    dirty = true;
    __android_log_print(ANDROID_LOG_WARN, "Transparency", "COLOR_LUT application failed; will retry");
  }
}
}  // namespace SeeThroughColor

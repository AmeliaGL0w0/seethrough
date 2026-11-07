#pragma once
#include "config-utils/shared/config-utils.hpp"

// Preserve JSON keys from the original Transparency configuration.
DECLARE_CONFIG(ModConfig) {
    CONFIG_VALUE(Enabled, bool, "enabled", true);
    CONFIG_VALUE(MenuEnabled, bool, "menu_enabled", false);
    CONFIG_VALUE(AllowProtectedMaps, bool, "allow_passthrough_on_modded_maps", false);
    CONFIG_VALUE(Opacity, float, "opacity", 1.0f); // legacy key; alpha.5 always uses full opacity
    CONFIG_VALUE(Brightness, float, "brightness", 0.0f);
    CONFIG_VALUE(Contrast, float, "contrast", 0.0f);
    CONFIG_VALUE(OutlineEffect, bool, "outline_effect", false); // independent experimental edge rendering
    CONFIG_VALUE(OutlineRed, float, "outline_red", 0.04f);
    CONFIG_VALUE(OutlineGreen, float, "outline_green", 0.62f);
    CONFIG_VALUE(OutlineBlue, float, "outline_blue", 0.76f);
    CONFIG_VALUE(OutlineHealthFlash, bool, "outline_health_flash", false); // health-loss flash and low-energy pulse
    CONFIG_VALUE(Saturation, float, "saturation", -0.50f); // legacy key, ignored by LUT
    CONFIG_VALUE(ColorMode, int, "color_mode", 0);
    CONFIG_VALUE(RgbRed, float, "rgb_red", 1.0f);
    CONFIG_VALUE(RgbGreen, float, "rgb_green", 1.0f);
    CONFIG_VALUE(RgbBlue, float, "rgb_blue", 1.0f);
    CONFIG_VALUE(HslHue, float, "hsl_hue", 0.0f);
    CONFIG_VALUE(HslSaturation, float, "hsl_saturation", 1.0f);
    CONFIG_VALUE(HslLightness, float, "hsl_lightness", 0.0f);
    CONFIG_VALUE(HsvHue, float, "hsv_hue", 0.0f);
    CONFIG_VALUE(HsvSaturation, float, "hsv_saturation", 1.0f);
    CONFIG_VALUE(HsvValue, float, "hsv_value", 1.0f);
};

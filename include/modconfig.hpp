#pragma once
#include "config-utils/shared/config-utils.hpp"

// Preserve JSON keys from the original Transparency configuration.
DECLARE_CONFIG(ModConfig) {
    CONFIG_VALUE(Enabled, bool, "enabled", true);
    CONFIG_VALUE(Opacity, float, "opacity", 0.30f);
    CONFIG_VALUE(Brightness, float, "brightness", -0.20f);
    CONFIG_VALUE(Contrast, float, "contrast", 0.45f);
    CONFIG_VALUE(Saturation, float, "saturation", -0.50f);
    CONFIG_VALUE(HideSceneObjects, bool, "hide_scene_objects", true);
    CONFIG_VALUE(LinkinParkHud, bool, "linkin_park_hud", true);
};

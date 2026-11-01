#pragma once
#include "config-utils/shared/config-utils.hpp"

// Preserve JSON keys from the original Transparency configuration.
DECLARE_CONFIG(ModConfig) {
    CONFIG_VALUE(Enabled, bool, "enabled", true);
    CONFIG_VALUE(MenuEnabled, bool, "menu_enabled", false);
    CONFIG_VALUE(DebugRestoreMenuCoreBeforeLevel, bool, "debug_restore_menu_core_before_level", true);
    CONFIG_VALUE(Opacity, float, "opacity", 0.30f);
    CONFIG_VALUE(Brightness, float, "brightness", -0.20f);
    CONFIG_VALUE(Contrast, float, "contrast", 0.45f);
    CONFIG_VALUE(Saturation, float, "saturation", -0.50f);
};

#pragma once
#include <string>
#include "GlobalNamespace/BeatmapKey.hpp"

// A selected-difficulty policy; never infer requirements from the mods
// installed on the headset or from the song title.
namespace MapPolicy {
void Initialize(bool overrideEnabled, void (*statusChanged)());
void SetOverride(bool enabled);
void BeginGameplay(GlobalNamespace::BeatmapKey const& key, bool isCustom, bool gameplayEnabled);
void BeginAlternativeGameplay(bool gameplayEnabled);
void EndGameplay();
bool IsGameplayPolicyActive();
bool AllowsPassthrough();
std::string StatusLine(bool gameplayEnabled);
}

#pragma once
#include <string>
#include "GlobalNamespace/BeatmapKey.hpp"

// A selected-difficulty policy; never infer requirements from the mods
// installed on the headset or from the song title.
namespace MapPolicy {
void Initialize(bool overrideEnabled, void (*statusChanged)());
void SetOverride(bool enabled);
// Side-effect-free preview for settings applied before GameplayCoreInstaller
// finishes; uses exactly the same map protection policy as BeginGameplay.
bool AllowsPassthroughForLaunchedBeatmap(GlobalNamespace::BeatmapKey const& key,
                                         bool isCustom);
void BeginGameplay(GlobalNamespace::BeatmapKey const& key, bool isCustom, bool gameplayEnabled);
void BeginAlternativeGameplay(bool gameplayEnabled);
// Only call after checking the exact tutorial scene AND a live TutorialController.
// Never overrides an already classified custom/mod-required map.
bool BeginVerifiedBuiltinTutorial(bool gameplayEnabled);
void EndGameplay();
bool IsGameplayPolicyActive();
bool AllowsPassthrough();
std::string StatusLine(bool gameplayEnabled);
}

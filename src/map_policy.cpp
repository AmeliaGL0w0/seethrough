#include "map_policy.hpp"
#include "playlist_whitelist.hpp"

#include "songcore/shared/SongCore.hpp"
#include "metacore-bs/shared/game.hpp"
#include "beatsaber-hook/shared/api.hpp"

#include <android/log.h>
#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr char const* kModId = "SeeThrough";

struct BeatmapIdentity {
  std::string levelId;
  int gameplayType = -1;
  int characteristic = -1;
  int difficulty = -1;
};

enum class Classification { NoMap, Normal, ChromaSuggested, Required, Unknown };

struct Selection {
  bool valid = false;
  bool custom = false;
  BeatmapIdentity key;
  Classification classification = Classification::NoMap;
  std::string detected;
};

Selection selected;
Classification playing = Classification::NoMap;
std::string playingDetails;
bool active = false;
bool overrideProtected = false;
bool blockedThisPlay = false;
bool playingWhitelisted = false;
void (*onStatusChanged)() = nullptr;

BeatmapIdentity Identity(GlobalNamespace::BeatmapKey const& key) {
  return {
      static_cast<std::string>(key.levelId),
      static_cast<int>(key.gameplayType),
      static_cast<int>(key.characteristic),
      static_cast<int>(key.difficulty)};
}

bool Same(BeatmapIdentity const& a, BeatmapIdentity const& b) {
  return a.levelId == b.levelId && a.gameplayType == b.gameplayType &&
         a.characteristic == b.characteristic && a.difficulty == b.difficulty;
}

std::string Normalize(std::string value) {
  std::string result;
  for (unsigned char c : value)
    if (std::isalnum(c)) result.push_back(static_cast<char>(std::tolower(c)));
  return result;
}

bool IsProtected(std::string const& name) {
  return name == "chroma" || name == "noodleextensions" || name == "vivify";
}

bool IsRequired(Classification c) { return c == Classification::Required; }
bool IsProtectedState(Classification c) {
  return c == Classification::Required || c == Classification::ChromaSuggested ||
         c == Classification::Unknown;
}
bool MayOverride(Classification c) {
  return c == Classification::Required || c == Classification::ChromaSuggested;
}
bool Allowed(Classification c, bool whitelisted) {
  return whitelisted || !IsProtectedState(c) ||
         (overrideProtected && MayOverride(c));
}

void Notify() { if (onStatusChanged) onStatusChanged(); }

char const* StateName(Classification c) {
  switch (c) {
  case Classification::NoMap: return "None selected";
  case Classification::Normal: return "Standard";
  case Classification::ChromaSuggested: return "Chroma suggested";
  case Classification::Required: return "Mod required";
  case Classification::Unknown: return "Unknown metadata";
  }
  return "Unknown";
}

void OnSelected(SongCore::API::LevelSelect::LevelWasSelectedEventArgs const& event) {
  selected = {};
  selected.valid = true;
  selected.custom = event.isCustom;
  selected.key = Identity(event.beatmapKey);
  selected.classification = event.isCustom ? Classification::Unknown : Classification::Normal;

  if (event.isCustom && event.customLevelDetails) {
    auto const& info = event.customLevelDetails->difficultyDetails;
    bool required = false, chromaSuggested = false;
    for (auto const& name : info.requirements) {
      auto normalized = Normalize(name);
      if (!IsProtected(normalized)) continue;
      if (!selected.detected.empty()) selected.detected += ", ";
      selected.detected += name + " (required)";
      required = true;
    }
    for (auto const& name : info.suggestions) {
      auto normalized = Normalize(name);
      if (!IsProtected(normalized)) continue;
      if (!selected.detected.empty()) selected.detected += ", ";
      selected.detected += name + " (suggested)";
      // Only Chroma suggestions are score-safe when overridden.
      if (normalized == "chroma") chromaSuggested = true;
      else required = true; // Unknown extension semantics: conservative.
    }
    selected.classification = required ? Classification::Required
                                      : chromaSuggested ? Classification::ChromaSuggested
                                                        : Classification::Normal;
  }

  __android_log_print(ANDROID_LOG_INFO, "Transparency",
      "MAP_POLICY select key=%s classification=%s details=%s override=%d",
      selected.key.levelId.c_str(), StateName(selected.classification),
      selected.detected.c_str(), overrideProtected);
  Notify();
}

void ApplyPlay(Classification c, std::string details, bool gameplayEnabled,
               bool whitelisted) {
  playing = c;
  playingDetails = std::move(details);
  playingWhitelisted = whitelisted;
  active = true;
  blockedThisPlay = gameplayEnabled && overrideProtected &&
                    IsRequired(c) && !playingWhitelisted;
  if (blockedThisPlay) {
    // MetaCoreBS blocks vanilla ProcessScore and cooperating external
    // leaderboard uploaders. Automatically releases at GameplaySceneEnded.
    MetaCore::Game::DisableScoreSubmissionOnce(kModId);
  }
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
      "MAP_POLICY play classification=%s details=%s gameplaySetting=%d allowed=%d scoreBlock=%d whitelist=%d metaCoreBlock=%d metaCoreSeeThrough=%d",
      StateName(c), playingDetails.c_str(), gameplayEnabled,
      Allowed(c, playingWhitelisted), blockedThisPlay, playingWhitelisted,
      MetaCore::Game::IsScoreSubmissionDisabled(),
      MetaCore::Game::GetScoreSubmissionDisablers().contains(kModId));
  if (blockedThisPlay)
    __android_log_print(ANDROID_LOG_WARN, "Transparency",
                        "SCORE_BLOCK per-play MetaCore restriction enabled");
  Notify();
}
} // namespace

namespace MapPolicy {
void Initialize(bool enabled, void (*statusChanged)()) {
  overrideProtected = enabled;
  onStatusChanged = statusChanged;
  SongCore::API::LevelSelect::GetLevelWasSelectedEvent() +=
      [](SongCore::API::LevelSelect::LevelWasSelectedEventArgs const& event) {
        OnSelected(event);
      };
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "MAP_POLICY SongCore selection listener installed, override=%d",
                      overrideProtected);
}

void SetOverride(bool enabled) {
  // This is a menu-only setting. Live gameplay uses the snapshotted policy.
  overrideProtected = enabled;
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "MAP_POLICY override=%d", enabled);
  Notify();
}

bool AllowsPassthroughForLaunchedBeatmap(GlobalNamespace::BeatmapKey const& key,
                                         bool isCustom) {
  if (!isCustom) return true;
  const auto identity = Identity(key);
  const bool matches = selected.valid && Same(identity, selected.key) &&
                       selected.custom == isCustom;
  const auto classification = matches ? selected.classification : Classification::Unknown;
  return Allowed(classification, PlaylistWhitelist::ContainsLevelId(identity.levelId));
}

void BeginGameplay(GlobalNamespace::BeatmapKey const& key, bool isCustom,
                   bool gameplayEnabled) {
  auto identity = Identity(key);
  const bool matches = selected.valid && Same(identity, selected.key) &&
                       selected.custom == isCustom;
  if (!isCustom) {
    ApplyPlay(Classification::Normal, "vanilla", gameplayEnabled, false);
  } else if (matches) {
    ApplyPlay(selected.classification, selected.detected, gameplayEnabled,
              PlaylistWhitelist::ContainsLevelId(identity.levelId));
  } else {
    __android_log_print(ANDROID_LOG_WARN, "Transparency",
        "MAP_POLICY selected key missing/mismatch: launched=%s selected=%s; fail closed",
        identity.levelId.c_str(), selected.valid ? selected.key.levelId.c_str() : "<none>");
    ApplyPlay(Classification::Unknown, "unverified custom difficulty", gameplayEnabled,
              PlaylistWhitelist::ContainsLevelId(identity.levelId));
  }
}

void BeginAlternativeGameplay(bool gameplayEnabled) {
  // Without the launched key, never trust an earlier *custom* selection.
  if (active) return;
  if (selected.valid && !selected.custom)
    ApplyPlay(Classification::Normal, "alternative vanilla", gameplayEnabled, false);
  else
    ApplyPlay(Classification::Unknown, "alternative gameplay key unavailable", gameplayEnabled, false);
}

bool BeginVerifiedBuiltinTutorial(bool gameplayEnabled) {
  // Caller MUST have verified TutorialEnvironment + live TutorialController.
  // An existing normal, required or suggested map policy is never replaced.
  // This resolves only the missing-key case for the actual Beat Saber tutorial.
  if (active && playing != Classification::Unknown) return false;
  ApplyPlay(Classification::Normal, "verified built-in tutorial", gameplayEnabled, false);
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "TUTORIAL_POLICY verified builtin controller; passthroughAllowed=%d",
                      AllowsPassthrough());
  return true;
}

void EndGameplay() {
  active = false;
  playing = Classification::NoMap;
  playingDetails.clear();
  blockedThisPlay = false;
  playingWhitelisted = false;
  // Do not release a MetaCore per-play ticket here: the score processing
  // event may occur after our manager's OnDestroy. MetaCore releases it
  // when the actual gameplay scene ends.
  Notify();
}
bool IsGameplayPolicyActive() { return active; }
bool AllowsPassthrough() { return !active || Allowed(playing, playingWhitelisted); }

std::string StatusLine(bool gameplayEnabled) {
  auto c = active ? playing : selected.classification;
  std::string detail = active ? playingDetails : selected.detected;
  bool whitelisted = active ? playingWhitelisted
                            : selected.valid && selected.custom &&
                              PlaylistWhitelist::ContainsLevelId(selected.key.levelId);
  auto mode = !gameplayEnabled ? "OFF (setting)" :
              Allowed(c, whitelisted) ? "ON (setting)" : "FORCED OFF";
  std::string scores = active && blockedThisPlay ? "BLOCKED this play" :
                       whitelisted ? "allowed by SeeThrough (playlist)" :
                       c == Classification::Unknown ? "UNVERIFIED" :
                       IsRequired(c) && overrideProtected && gameplayEnabled
                           ? "BLOCK on play"
                           : "allowed by SeeThrough";
  return std::string("Map: ") + (detail.empty() ? StateName(c) : detail) +
         (whitelisted ? " [BeatSaver whitelist]" : "") +
         "\nPassthrough: " + mode + " | Scores: " + scores +
         "\n" + PlaylistWhitelist::Status();
}
} // namespace MapPolicy

#include "main.hpp"
#include "freeze_guard.hpp"
#include "map_policy.hpp"
#include "playlist_whitelist.hpp"
#include "color_lut.hpp"

#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML-Lite/Creation/Layout.hpp"
#include "bsml/shared/BSML-Lite/Creation/Settings.hpp"
#include "bsml/shared/Helpers/creation.hpp"
#include "bsml/shared/BSML/Components/Settings/ToggleSetting.hpp"
#include "custom-types/shared/macros.hpp"
#include "custom-types/shared/register.hpp"
#include "UnityEngine/MonoBehaviour.hpp"
#include "HMUI/FlowCoordinator.hpp"
#include "HMUI/ViewController.hpp"
#include "GlobalNamespace/EnvironmentSceneSetup.hpp"
#include "GlobalNamespace/EnvironmentSceneSetupData.hpp"
#include "GlobalNamespace/GameplayCoreInstaller.hpp"
#include "GlobalNamespace/GameEnergyCounter.hpp"
#include "GlobalNamespace/GameplayCoreSceneSetupData.hpp"
#include "songcore/shared/SongLoader/CustomBeatmapLevel.hpp"
#include "bsml/shared/BSML-Lite/Creation/Misc.hpp"
#include "GlobalNamespace/MainMenuViewController.hpp"
#include "GlobalNamespace/OVRCameraRig.hpp"
#include "GlobalNamespace/OVRManager.hpp"
#include "GlobalNamespace/OVROverlay.hpp"
#include "GlobalNamespace/OVRPassthroughLayer.hpp"
#include "GlobalNamespace/OVRPlugin.hpp"
#include "GlobalNamespace/OVRPose.hpp"
#include "GlobalNamespace/StandardLevelGameplayManager.hpp"
#include "GlobalNamespace/ResultsViewController.hpp"
#include "GlobalNamespace/LevelCompletionResults.hpp"
#include "GlobalNamespace/LevelCompletionResultsBase.hpp"
#include "GlobalNamespace/TutorialController.hpp"
#include "GlobalNamespace/TrackLaneRing.hpp"
#include "GlobalNamespace/TubeBloomPrePassLightWithId.hpp"
#include "GlobalNamespace/TubeBloomPrePassLight.hpp"
#include "GlobalNamespace/BeatmapCharacteristic.hpp"
#include "GlobalNamespace/BeatLine.hpp"
#include "GlobalNamespace/TubeBloomPrePassLight.hpp"
#include "scotland2/shared/modloader.h"
#include "UnityEngine/Camera.hpp"
#include "UnityEngine/CanvasGroup.hpp"
#include "UnityEngine/CameraClearFlags.hpp"
#include "UnityEngine/Behaviour.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/Component.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Object.hpp"
#include "UnityEngine/Renderer.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/UI/LayoutElement.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "TMPro/TextAlignmentOptions.hpp"
#include "UnityEngine/Vector3.hpp"

#include <android/log.h>
#include <atomic>
#include <dlfcn.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <chrono>
#include <string>
#include <string_view>
#include <span>
#include <vector>
#include <unordered_map>
#include <unordered_set>

// A small persistent Unity component retries underlay creation/submission in
// menus, where StandardLevelGameplayManager::Update never runs.
DECLARE_CLASS_CODEGEN(SeeThroughRuntime, MenuTicker, ::UnityEngine::MonoBehaviour) {
    DECLARE_INSTANCE_METHOD(void, Update);
};
DEFINE_TYPE(SeeThroughRuntime, MenuTicker);

// Main-menu Mods entry. Keep the Solo gameplay toggles separate from the
// customization sliders so the Solo Mods tab stays uncluttered.
DECLARE_CLASS_CODEGEN(SeeThroughRuntime, CustomizationViewController, HMUI::ViewController) {
    DECLARE_OVERRIDE_METHOD_MATCH(void, DidActivate, &HMUI::ViewController::DidActivate,
                                  bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling);
};
DEFINE_TYPE(SeeThroughRuntime, CustomizationViewController);

DECLARE_CLASS_CODEGEN(SeeThroughRuntime, CustomizationFlowCoordinator, HMUI::FlowCoordinator) {
    DECLARE_INSTANCE_FIELD(SeeThroughRuntime::CustomizationViewController*, customizationView);
    DECLARE_INSTANCE_METHOD(void, Awake);
    DECLARE_OVERRIDE_METHOD_MATCH(void, DidActivate, &HMUI::FlowCoordinator::DidActivate,
                                  bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling);
    DECLARE_OVERRIDE_METHOD_MATCH(void, BackButtonWasPressed,
                                  &HMUI::FlowCoordinator::BackButtonWasPressed,
                                  HMUI::ViewController* topViewController);
};
DEFINE_TYPE(SeeThroughRuntime, CustomizationFlowCoordinator);

static modloader::ModInfo modInfo{MOD_ID, VERSION, 0};
// Stores the ID and version of our mod, and is sent to
// the modloader upon startup

namespace {
constexpr std::string_view kGameplayEnabledConfigKey = "enabled";
constexpr std::string_view kMenuEnabledConfigKey = "menu_enabled";
constexpr std::string_view kBrightnessConfigKey = "brightness";
constexpr std::string_view kContrastConfigKey = "contrast";
constexpr std::string_view kPassthroughObjectName = "TransparencyPassthroughLayer";
constexpr float kDefaultPassthroughBrightness = 0.0f;
constexpr float kDefaultPassthroughContrast = 0.0f;

struct CameraState {
  ::UnityW<::UnityEngine::Camera> camera;
  ::UnityEngine::CameraClearFlags clearFlags;
  ::UnityEngine::Color backgroundColor;
};

bool gameplayPassthroughEnabled = true;
bool menuPassthroughEnabled = false; // Safe opt-in: menu scene layout is not included in EnvInfo.
bool inLevel = false;
bool inMainMenu = false;
// Alpha.4: song-finished is NOT scene teardown. Keep the passthrough
// underlay and cleaned environment intact until OnDestroy/menu recovery.
bool songFinishPending = false;
std::chrono::steady_clock::time_point songFinishStartedAt{};
int songFinishOverlayTicks = 0;
// Based exclusively on the *launched* BeatmapKey, never on the selected song
// or the environment name. Only 90/360 degree modes have their BeatLine
// visuals suppressed; the BeatLineManager (including HUD rotation) stays live.
// GridEnvironment alpha.3 lifecycle. The scene ID comes from actual
// EnvironmentSceneSetupData, not a guessed level ID or an object name.
bool gridEnvironmentActive = false;
std::string gridEnvironmentName;
int gridCubeScanBudget = 0;
int gridCubeScanNumber = 0;
int gridCubeLogBudget = 0;
int gridCubeEnableSuppressed = 0;
int gridCubeGroupsLeft = 0, gridCubeGroupsRight = 0, gridCubeGroupsFront = 0;
struct GridCubeRendererState {
  ::UnityW<::UnityEngine::Renderer> renderer;
  bool originallyEnabled;
};
std::vector<GridCubeRendererState> gridCubeRenderers;
bool restoringGridCubeRenderers = false;

bool rotationalBeatmapActive = false;
int rotationalCharacteristic = -1;
int beatLineSuppressedUpdates = 0;
int beatLineSuppressionLogBudget = 4;
bool bsmlRegistered = false;
int sceneRefreshPasses = 0;
int tutorialCleanupLogBudget = 4;
int tutorialDiagnosticBudget = 8;
bool passthroughUnsupportedLogged = false;
bool passthroughInitRequestedLogged = false;
bool passthroughPendingLogged = false;
bool passthroughInitializedLogged = false;
bool passthroughFailedLogged = false;
bool ovrManagerPassthroughRequested = false;
bool ovrManagerStateCaptured = false;
bool originalOvrManagerPassthroughEnabled = false;
bool ovrManagerTargetLogged = false;
bool lastOvrManagerTarget = false;
bool passthroughLayerLifecycleForced = false;
int passthroughLayerStateLogsRemaining = 8;
bool ovrManagerLookupLogged = false;
// Meta Contextual Boundary API request state. Never suppress until an
// actual SeeThrough passthrough layer has submitted successfully.
bool boundarySuppressionDesired = false;
bool boundarySuppressionConfirmed = true;
std::chrono::steady_clock::time_point boundaryLastRequest{};
int boundaryFailureLogBudget = 8;
bool cameraRigLookupLogged = false;
int directOverlayCreateAttemptsRemaining = 24;
int overlayCreateHookLogsRemaining = 8;
int overlaySubmitHookLogsRemaining = 24;
int directOverlaySubmitFrameIndex = 0;
int directOverlaySubmitLogsRemaining = 60;
bool passthroughStyleLogged = false;
SeeThroughColor::Settings colorSettings{};
// Independent Meta passthrough edge highlighting. Keep LUT brightness and
// contrast editable during tuning; no forced/temporary value overrides.
bool outlineEffectEnabled = false;
float outlineRed = 0.04f;
float outlineGreen = 0.62f;
float outlineBlue = 0.76f;

// Static RGB outlines and health-reactive red outlines are mutually exclusive.
// Keep animations ephemeral and never write them into the saved RGB values.
bool outlineHealthFlashEnabled = false;
bool outlineDamageFlashActive = false;
bool outlineCriticalPulseActive = false;
bool outlineRecoveryFadeActive = false;
bool outlineDeathRampActive = false;
bool outlineDeathHoldActive = false;
float outlineRecoveryFadeFrom = 0.0f;
float outlineDeathRampFrom = 0.0f;
std::chrono::steady_clock::time_point outlineDamageFlashStartedAt{};
std::chrono::steady_clock::time_point outlineCriticalPulseStartedAt{};
std::chrono::steady_clock::time_point outlineRecoveryFadeStartedAt{};
std::chrono::steady_clock::time_point outlineDeathRampStartedAt{};
// ResultsViewController is a menu scene: gameplay state has been destroyed
// when the failed-results panel becomes active.
bool failureResultsPending = false;
bool failureResultsHoldActive = false;
bool failureResultsFadeActive = false;
std::chrono::steady_clock::time_point failureResultsFadeStartedAt{};
constexpr float kFailureResultsFadeSeconds = 0.40f;
int outlineDynamicStyleLogBudget = 8;
int outlineHealthEventLogBudget = 18;

void ResetHealthOutlineAnimation() {
  outlineDamageFlashActive = false;
  outlineCriticalPulseActive = false;
  outlineRecoveryFadeActive = false;
  outlineRecoveryFadeFrom = 0.0f;
  outlineDeathRampActive = false;
  outlineDeathHoldActive = false;
  outlineDeathRampFrom = 0.0f;
}

void EnforceExclusiveOutlineConfig(char const* context) {
  // Invalid combinations can be introduced by manually editing the config.
  // Fail closed: neither option wins. Persist the safe state for next launch.
  if (!outlineEffectEnabled || !outlineHealthFlashEnabled) return;
  outlineEffectEnabled = false;
  outlineHealthFlashEnabled = false;
  ResetHealthOutlineAnimation();
  getModConfig().OutlineEffect.SetValue(false);
  getModConfig().OutlineHealthFlash.SetValue(false);
  __android_log_print(ANDROID_LOG_WARN, "Transparency",
      "OUTLINE_CONFIG_CONFLICT source=%s both enabled; reset both OFF", context);
}

// BSML's scrollable settings container lays out direct children correctly.
 // Nested VerticalLayoutGroups did not reserve height and made all sliders overlap.
 // Keep the individual slider GameObjects as direct rows; only toggle their visibility.
std::array<::UnityW<::UnityEngine::GameObject>, 3> rgbModeRows{};
std::array<::UnityW<::UnityEngine::GameObject>, 3> hslModeRows{};
std::array<::UnityW<::UnityEngine::GameObject>, 3> hsvModeRows{};
std::array<::UnityW<::UnityEngine::GameObject>, 3> outlineColorRows{};
::UnityW<::UnityEngine::CanvasGroup> outlineToggleGroup;
::UnityW<::UnityEngine::CanvasGroup> outlineHealthToggleGroup;

void RefreshOutlineRows() {
  // The outline RGB settings are separate from the main passthrough RGB mode.
  // Keep them in the normal scroll layout, but only show them when enabled.
  for (auto& row : outlineColorRows)
    if (row) row->SetActive(outlineEffectEnabled);
}

void RefreshOutlineModeControls() {
  RefreshOutlineRows();
  // A CanvasGroup greys out the entire BSML row and blocks its child toggle.
  // Callback guards below independently enforce the same rule.
  if (outlineToggleGroup) {
    outlineToggleGroup->set_alpha(outlineHealthFlashEnabled ? 0.45f : 1.0f);
    outlineToggleGroup->set_interactable(!outlineHealthFlashEnabled);
    outlineToggleGroup->set_blocksRaycasts(!outlineHealthFlashEnabled);
  }
  if (outlineHealthToggleGroup) {
    outlineHealthToggleGroup->set_alpha(outlineEffectEnabled ? 0.45f : 1.0f);
    outlineHealthToggleGroup->set_interactable(!outlineEffectEnabled);
    outlineHealthToggleGroup->set_blocksRaycasts(!outlineEffectEnabled);
  }
}

void RefreshModeGroups() {
  const auto showRows = [](auto& rows, bool visible) {
    for (auto& row : rows)
      if (row) row->SetActive(visible);
  };
  showRows(rgbModeRows, colorSettings.mode == SeeThroughColor::Mode::RGB);
  showRows(hslModeRows, colorSettings.mode == SeeThroughColor::Mode::HSL);
  showRows(hsvModeRows, colorSettings.mode == SeeThroughColor::Mode::HSV);
}

::UnityW<::GlobalNamespace::OVRPassthroughLayer> passthroughLayer;
std::vector<CameraState> changedCameras;

// Exclusive environment hiding strategy: deactivate decorative children of the
// actual Environment root. Do not globally disable Renderer components.
// Never destroy Unity objects: scene installers may retain references to them.
std::vector<::UnityW<::UnityEngine::GameObject>> hiddenSceneObjects;
// Separate from gameplay environment objects: menu cleanup is explicit,
// reversible, and targets exact tested menu paths (not global Renderer filters).
std::vector<::UnityW<::UnityEngine::GameObject>> hiddenMenuObjects;
int menuDiscoveryLogBudget = 36;
bool menuHierarchyDumped = false;
::UnityW<::UnityEngine::GameObject> menuTickerObject;
// Only this isolated prefab may cross from the menu to gameplay. The source
// stays part of the vanilla menu, with its version labels fully preserved.
::UnityW<::UnityEngine::GameObject> gameplayMenuFeetCopy;
::UnityW<::UnityEngine::Transform> menuFeetSourceTransform;
::UnityW<::UnityEngine::Transform> menuFeetOriginalParent;
bool menuFeetSourceReparented = false;
int menuFeetSearchBudget = 3;
int menuTickerFrames = 0;
int menuOverlayRetryFrames = 0;
int menuOverlayRetryCycles = 0;
bool menuSceneLoadedLastReported = false;
struct HudTransformState {
  ::UnityW<::UnityEngine::Transform> transform;
  ::UnityEngine::Vector3 originalPosition;
};
std::vector<HudTransformState> modifiedHudTransforms;

int environmentCleanupDelayFrames = 0;
int ringScanTick = 0;
// A one-second discovery window begins with the FIRST actual ring scan, not
// GameplayCoreInstaller. Campaign can take >1 second to construct its scene,
// leaving the old window expired before the first cleanup pass ran.
std::chrono::steady_clock::time_point ringScanWindowStart{};
bool ringScanWindowStarted = false;

void ResetRingScanWindow() {
  // Re-arm the first scan after a new scene is created (including restart).
  // No time passes against the ring budget until scene cleanup actually runs.
  ringScanWindowStarted = false;
  ringScanTick = 0;
}
bool RingScanWindowOpen() {
  return !ringScanWindowStarted ||
         std::chrono::steady_clock::now() - ringScanWindowStart <
             std::chrono::seconds(1);
}
int ringScanLogBudget = 12;
int ringScanPathLogBudget = 10;
int gameplaySessionId = 0;
int gameplayFallbackTick = 0;
int gameplayFallbackLogBudget = 24;
bool exitTraceActive = false;
// Nonstandard gameplay installers (Tutorial) can finish EnvironmentSceneSetup
// while the menu hierarchy is still alive. Defer entering gameplay until it
// has disappeared for several frames and a standard installer hasn't arrived.
bool pendingAlternativeGameplay = false;
int pendingAlternativeMenuAbsentSamples = 0;
// Campaign uses another gameplay manager and can return without hitting the
// StandardLevelGameplayManager exit hooks. Only recover after we have actually
// observed the menu disappear during this gameplay session.
bool gameplaySawMenuDisappear = false;
// One full cleanup per loaded nonstandard gameplay environment. Restarting
// Campaign resets the budget in EnvironmentSceneSetup_InstallBindings.
constexpr int kMaxAlternativeGameplayCleanupPasses = 1;
int alternativeGameplayCleanupPasses = 0;
int alternativeGameplayCleanupAttempts = 0;


bool EffectShouldRun() {
  return (inLevel && gameplayPassthroughEnabled && MapPolicy::AllowsPassthrough()) ||
         (!inLevel && ((inMainMenu && menuPassthroughEnabled) ||
                       failureResultsHoldActive || failureResultsFadeActive));
}

// This is published only by SeeThrough's Unity lifecycle thread. It is safe
// for GraphicsTweaks' GLES thread to read, without touching Unity objects.
std::atomic<int> publishedPassthroughForScene{0};

// Optional optimization integration: GT isn't required for SeeThrough.
// Notify it when the actual visible-layer state changes so it can refresh
// its depth-texture policy on this same Unity thread.
void PublishPassthroughForScene(bool enabled) {
  const int value = enabled ? 1 : 0;
  const int previous = publishedPassthroughForScene.exchange(
      value, std::memory_order_acq_rel);
  if (previous == value) return;

  void* gt = dlopen("libgraphicstweaks.so", RTLD_NOW | RTLD_NOLOAD);
  if (!gt) return;
  using NotifyFn = void (*)(int);
  auto notify = reinterpret_cast<NotifyFn>(
      dlsym(gt, "GraphicsTweaks_OnSeeThroughPassthroughChanged"));
  if (notify) notify(value);
  dlclose(gt);
}

void AndroidInfo(char const* message) { __android_log_print(ANDROID_LOG_INFO, "Transparency", "%s", message); }

constexpr float kOutlineMissFlashDuration = 0.80f;
constexpr float kOutlineRecoveryFadeDuration = 0.80f;
constexpr float kOutlineDeathRampDuration = 0.40f;

// Seamless linear triangle pulse: no return to black while energy is critical.
// t=0.00: 0.20, t=0.50: 0.65, t=1.00: 0.20, repeating.
float CriticalPulseRed(double elapsed) {
  const float t = static_cast<float>(
      std::fmod(std::max(0.0, elapsed), 1.0));
  if (t < 0.50f) return 0.20f + 0.45f * (t / 0.50f);
  return 0.65f - 0.45f * ((t - 0.50f) / 0.50f);
}

// Calculate the currently visible health red before switching animation
// modes so recovery can fade from the exact current pulse/flash intensity.
float EvaluateHealthOutlineRed(std::chrono::steady_clock::time_point now) {
  // Death is terminal for this gameplay session. It overrides damage flashes,
  // critical pulse and recovery so the red ramp cannot be interrupted.
  if (outlineDeathHoldActive) return 1.0f;
  if (outlineDeathRampActive) {
    const double elapsed = std::chrono::duration<double>(
        now - outlineDeathRampStartedAt).count();
    if (elapsed >= kOutlineDeathRampDuration) {
      outlineDeathRampActive = false;
      outlineDeathHoldActive = true;
      return 1.0f;
    }
    const float t = std::clamp(
        static_cast<float>(elapsed / kOutlineDeathRampDuration), 0.0f, 1.0f);
    return std::clamp(outlineDeathRampFrom +
        (1.0f - outlineDeathRampFrom) * t, 0.0f, 1.0f);
  }
  float red = 0.0f;
  if (outlineDamageFlashActive) {
    const double seconds = std::chrono::duration<double>(
        now - outlineDamageFlashStartedAt).count();
    if (seconds < kOutlineMissFlashDuration)
      red = 1.0f - static_cast<float>(seconds / kOutlineMissFlashDuration);
    else
      outlineDamageFlashActive = false;
  }
  if (outlineCriticalPulseActive) {
    const double seconds = std::chrono::duration<double>(
        now - outlineCriticalPulseStartedAt).count();
    red = std::max(red, CriticalPulseRed(seconds));
  }
  if (outlineRecoveryFadeActive) {
    const double seconds = std::chrono::duration<double>(
        now - outlineRecoveryFadeStartedAt).count();
    if (seconds < kOutlineRecoveryFadeDuration)
      red = std::max(red, outlineRecoveryFadeFrom *
          (1.0f - static_cast<float>(seconds / kOutlineRecoveryFadeDuration)));
    else
      outlineRecoveryFadeActive = false;
  }
  return std::clamp(red, 0.0f, 1.0f);
}

// Returns true only if the OVR style changed, so the persistent ticker can
// synchronize dynamic updates without redundant per-frame overlay writes.
bool ApplyPassthroughVisualStyle() {
  if (!passthroughLayer) return false;

  // The existing RGB/HSL/HSV, brightness and contrast LUT is independent.
  SeeThroughColor::Apply(passthroughLayer);
  EnforceExclusiveOutlineConfig("ApplyPassthroughVisualStyle");
  const auto now = std::chrono::steady_clock::now();
  const float gameplayRed =
      (outlineHealthFlashEnabled && inLevel) ? EvaluateHealthOutlineRed(now) : 0.0f;
  float resultsRed = 0.0f;
  if (outlineHealthFlashEnabled && !inLevel) {
    if (failureResultsHoldActive) {
      resultsRed = 1.0f;
    } else if (failureResultsFadeActive) {
      const double elapsed = std::chrono::duration<double>(
          now - failureResultsFadeStartedAt).count();
      if (elapsed < kFailureResultsFadeSeconds) {
        resultsRed = std::clamp(1.0f -
            static_cast<float>(elapsed / kFailureResultsFadeSeconds), 0.0f, 1.0f);
      } else {
        failureResultsFadeActive = false;
      }
    }
  }
  const float dynamicRed = inLevel ? gameplayRed : resultsRed;
  const bool dynamicOutlineActive = dynamicRed > 0.0001f ||
      (outlineHealthFlashEnabled &&
       ((inLevel && (outlineCriticalPulseActive || outlineDeathRampActive ||
                     outlineDeathHoldActive)) || failureResultsHoldActive));

  // Exclusive modes: the user's static RGB never mixes with health red.
  const bool effectiveEnabled = outlineEffectEnabled || dynamicOutlineActive;
  const float desiredRed = outlineEffectEnabled ? outlineRed : dynamicRed;
  const float desiredGreen = outlineEffectEnabled ? outlineGreen : 0.0f;
  const float desiredBlue = outlineEffectEnabled ? outlineBlue : 0.0f;
  bool styleChanged = false;
  const bool toggleChanged =
      passthroughLayer->get_edgeRenderingEnabled() != effectiveEnabled;
  if (toggleChanged) {
    passthroughLayer->set_edgeRenderingEnabled(effectiveEnabled);
    styleChanged = true;
  }
  if (effectiveEnabled) {
    const auto current = passthroughLayer->get_edgeColor();
    const auto same = [](float a, float b) { return std::abs(a - b) < 0.0001f; };
    if (!same(current.r, desiredRed) || !same(current.g, desiredGreen) ||
        !same(current.b, desiredBlue) || !same(current.a, 1.0f)) {
      passthroughLayer->set_edgeColor(::UnityEngine::Color(
          desiredRed, desiredGreen, desiredBlue, 1.0f));
      styleChanged = true;
    }
  }

  if (styleChanged) {
    passthroughLayer->SetStyleDirty();
    // Pulse/flash update every frame; avoid spamming logcat at 90/120 Hz.
    if (toggleChanged || !dynamicOutlineActive || outlineDynamicStyleLogBudget-- > 0)
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
          "OUTLINE_STYLE enabled=%d base=%d health=%d boost=%.3f rgb=%.3f,%.3f,%.3f",
          effectiveEnabled, outlineEffectEnabled, dynamicOutlineActive, dynamicRed,
          desiredRed, desiredGreen, desiredBlue);
  }
  return styleChanged;
}

void LogPassthroughRuntimeState(char const* context) {
  auto state = ::GlobalNamespace::OVRPlugin::GetInsightPassthroughInitializationState();
  bool supported = ::GlobalNamespace::OVRManager::IsInsightPassthroughSupported();
  bool initialized = ::GlobalNamespace::OVRManager::IsInsightPassthroughInitialized();
  bool pending = ::GlobalNamespace::OVRManager::IsInsightPassthroughInitPending();
  bool failed = ::GlobalNamespace::OVRManager::HasInsightPassthroughInitFailed();
  int32_t stateValue = static_cast<int32_t>(state);

  __android_log_print(ANDROID_LOG_INFO, "Transparency", "%s: supported=%d initialized=%d pending=%d failed=%d state=%d", context, supported, initialized, pending, failed,
                      stateValue);
  PaperLogger.info("{}: supported={}, initialized={}, pending={}, failed={}, state={}", context, supported, initialized, pending, failed, stateValue);
}

void LogPassthroughLayerState(char const* context, bool force = false) {
  if (!force) {
    if (passthroughLayerStateLogsRemaining <= 0) {
      return;
    }
    passthroughLayerStateLogsRemaining--;
  }

  if (!passthroughLayer) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "%s: passthroughLayer=null", context);
    PaperLogger.info("{}: passthroughLayer=null", context);
    return;
  }

  auto layerObject = passthroughLayer->get_gameObject();
  bool layerEnabled = passthroughLayer->get_enabled();
  bool layerActive = layerObject && layerObject->get_activeInHierarchy();
  bool layerActiveSelf = layerObject && layerObject->get_activeSelf();
  bool layerHidden = passthroughLayer->__cordl_internal_get_hidden();
  bool cameraRigInitialized = passthroughLayer->__cordl_internal_get_cameraRigInitialized();
  bool hasCameraRig = passthroughLayer->__cordl_internal_get_cameraRig();

  auto overlay = passthroughLayer->__cordl_internal_get_passthroughOverlay();
  bool hasOverlay = overlay;
  bool overlayEnabled = false;
  bool overlayActive = false;
  bool overlayHidden = false;
  int32_t overlayLayerId = -1;
  int32_t overlayType = -1;
  int32_t overlayShape = -1;
  int32_t overlayCurrentShape = -1;
  int32_t overlayCompositionDepth = 0;

  if (overlay) {
    auto overlayObject = overlay->get_gameObject();
    overlayEnabled = overlay->get_enabled();
    overlayActive = overlayObject && overlayObject->get_activeInHierarchy();
    overlayHidden = overlay->__cordl_internal_get_hidden();
    overlayLayerId = overlay->get_layerId();
    overlayType = static_cast<int32_t>(overlay->__cordl_internal_get_currentOverlayType());
    overlayShape = static_cast<int32_t>(passthroughLayer->get_overlayShape());
    overlayCurrentShape = static_cast<int32_t>(overlay->__cordl_internal_get_currentOverlayShape());
    overlayCompositionDepth = overlay->__cordl_internal_get_compositionDepth();
  }

  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "%s: layer enabled=%d active=%d activeSelf=%d hidden=%d cameraRig=%d cameraRigInit=%d overlay=%d overlayEnabled=%d overlayActive=%d overlayHidden=%d overlayId=%d "
                      "overlayType=%d overlayShape=%d overlayCurrentShape=%d overlayDepth=%d",
                      context, layerEnabled, layerActive, layerActiveSelf, layerHidden, hasCameraRig, cameraRigInitialized, hasOverlay, overlayEnabled, overlayActive, overlayHidden,
                      overlayLayerId, overlayType, overlayShape, overlayCurrentShape, overlayCompositionDepth);
  PaperLogger.info(
      "{}: layer enabled={}, active={}, activeSelf={}, hidden={}, cameraRig={}, cameraRigInit={}, overlay={}, overlayEnabled={}, overlayActive={}, overlayHidden={}, overlayId={}, overlayType={}, "
      "overlayShape={}, overlayCurrentShape={}, overlayDepth={}",
      context, layerEnabled, layerActive, layerActiveSelf, layerHidden, hasCameraRig, cameraRigInitialized, hasOverlay, overlayEnabled, overlayActive, overlayHidden, overlayLayerId, overlayType,
      overlayShape, overlayCurrentShape, overlayCompositionDepth);
}

::UnityW<::GlobalNamespace::OVRManager> FindOvrManager() {
  auto manager = ::GlobalNamespace::OVRManager::get_instance();
  if (manager) {
    return manager;
  }

  manager = ::UnityEngine::Object::FindObjectOfType<::GlobalNamespace::OVRManager*>(true);
  if (manager) {
    ::GlobalNamespace::OVRManager::set_instance(manager);
  }

  if (!ovrManagerLookupLogged || manager) {
    ovrManagerLookupLogged = true;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "OVRManager lookup fallback manager=%d", static_cast<bool>(manager));
    PaperLogger.info("OVRManager lookup fallback manager={}", static_cast<bool>(manager));
  }

  return manager;
}

::UnityW<::GlobalNamespace::OVRCameraRig> FindOvrCameraRig() {
  auto rig = ::UnityEngine::Object::FindObjectOfType<::GlobalNamespace::OVRCameraRig*>(true);
  if (!cameraRigLookupLogged || rig) {
    cameraRigLookupLogged = true;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "OVRCameraRig lookup rig=%d", static_cast<bool>(rig));
    PaperLogger.info("OVRCameraRig lookup rig={}", static_cast<bool>(rig));
  }

  return rig;
}

void AttachCameraRigIfAvailable() {
  if (!passthroughLayer || passthroughLayer->__cordl_internal_get_cameraRig()) {
    return;
  }

  auto rig = FindOvrCameraRig();
  if (!rig) {
    return;
  }

  passthroughLayer->__cordl_internal_set_cameraRig(rig);
  passthroughLayer->__cordl_internal_set_cameraRigInitialized(true);
  AndroidInfo("Attached OVRCameraRig to passthrough layer.");
  PaperLogger.info("Attached OVRCameraRig to passthrough layer.");
}

::UnityW<::GlobalNamespace::OVROverlay> GetPassthroughOverlay() {
  if (!passthroughLayer) {
    return nullptr;
  }

  return passthroughLayer->__cordl_internal_get_passthroughOverlay();
}

bool IsTransparencyOverlay(::GlobalNamespace::OVROverlay* overlay) {
  auto currentOverlay = GetPassthroughOverlay();
  return overlay && currentOverlay && overlay == static_cast<::GlobalNamespace::OVROverlay*>(currentOverlay);
}

void TryCreateOverlayLayerDirectly(char const* context) {
  if (directOverlayCreateAttemptsRemaining <= 0) {
    return;
  }

  if (!passthroughLayer) {
    directOverlayCreateAttemptsRemaining--;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "direct OVROverlay CreateLayer skipped from %s: passthroughLayer=null attemptsLeft=%d", context,
                        directOverlayCreateAttemptsRemaining);
    return;
  }

  auto overlay = GetPassthroughOverlay();
  if (!overlay) {
    directOverlayCreateAttemptsRemaining--;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "direct OVROverlay CreateLayer skipped from %s: overlay=null attemptsLeft=%d", context, directOverlayCreateAttemptsRemaining);
    return;
  }

  int32_t beforeLayerId = overlay->get_layerId();
  if (beforeLayerId != 0) {
    directOverlayCreateAttemptsRemaining = 0;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "direct OVROverlay CreateLayer skipped from %s: existingLayerId=%d", context, beforeLayerId);
    return;
  }

  directOverlayCreateAttemptsRemaining--;
  auto shape = ::GlobalNamespace::OVRPlugin_OverlayShape::ReconstructionPassthrough;
  auto size = ::GlobalNamespace::OVRPlugin_Sizei(0, 0);
  int32_t flags = static_cast<int32_t>(::GlobalNamespace::OVRPlugin_LayerFlags::NoAllocation);

  try {
    overlay->InitOVROverlay();
    bool created = overlay->CreateLayer(1, 1, ::GlobalNamespace::OVRPlugin_EyeTextureFormat::Default, flags, size, shape);
    int32_t afterLayerId = overlay->get_layerId();

    __android_log_print(ANDROID_LOG_INFO, "Transparency", "direct OVROverlay CreateLayer from %s result=%d beforeId=%d afterId=%d flags=%d shape=%d attemptsLeft=%d", context,
                        created, beforeLayerId, afterLayerId, flags, static_cast<int32_t>(shape), directOverlayCreateAttemptsRemaining);
    PaperLogger.info("direct OVROverlay CreateLayer from {} result={}, beforeId={}, afterId={}, flags={}, shape={}, attemptsLeft={}", context, created, beforeLayerId, afterLayerId,
                     flags, static_cast<int32_t>(shape), directOverlayCreateAttemptsRemaining);

    overlay->set_enabled(true);
    overlay->__cordl_internal_set_hidden(false);
  } catch (...) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "direct OVROverlay CreateLayer from %s threw; attemptsLeft=%d", context, directOverlayCreateAttemptsRemaining);
    PaperLogger.warn("direct OVROverlay CreateLayer from {} threw; attemptsLeft={}", context, directOverlayCreateAttemptsRemaining);
  }
}

void RequestBoundarySuppression(bool suppress, char const* context) {
  const bool stateChanged = boundarySuppressionDesired != suppress;
  if (stateChanged) {
    boundarySuppressionDesired = suppress;
    boundarySuppressionConfirmed = false;
  }

  // Most calls are from the overlay's per-frame submit. Fast-path them
  // before looking up any Unity objects (a manager search may traverse a
  // large scene and would undo the level-load performance improvements).
  if (boundarySuppressionConfirmed) return;
  const auto now = std::chrono::steady_clock::now();
  if (!stateChanged && now - boundaryLastRequest < std::chrono::seconds(1))
    return;
  boundaryLastRequest = now;

  // Keep OVRManager's requested state consistent with its passthrough layer.
  // On some Beat Saber Quest scenes OVRManager.instance is absent, so this
  // field alone is not sufficient: also use the underlying OVRPlugin API.
  auto manager = FindOvrManager();
  if (manager) {
    manager->__cordl_internal_set_shouldBoundaryVisibilityBeSuppressed(suppress);
  }

  try {
    auto result = ::GlobalNamespace::OVRPlugin::RequestBoundaryVisibility(
        suppress ? ::GlobalNamespace::OVRPlugin_BoundaryVisibility::Suppressed
                 : ::GlobalNamespace::OVRPlugin_BoundaryVisibility::NotSuppressed);
    const int code = static_cast<int>(result);
    boundarySuppressionConfirmed = code == 0;
    if (stateChanged || boundarySuppressionConfirmed || boundaryFailureLogBudget-- > 0) {
      __android_log_print(boundarySuppressionConfirmed ? ANDROID_LOG_INFO : ANDROID_LOG_WARN,
                          "Transparency",
                          "BOUNDARY_REQUEST source=%s suppressed=%d result=%d manager=%d systemSuppressed=%d",
                          context, suppress, code, static_cast<bool>(manager),
                          manager ? static_cast<int>(manager->get_isBoundaryVisibilitySuppressed()) : -1);
    }
  } catch (...) {
    if (boundaryFailureLogBudget-- > 0) {
      __android_log_print(ANDROID_LOG_WARN, "Transparency",
                          "BOUNDARY_REQUEST exception source=%s suppressed=%d",
                          context, suppress);
    }
  }
}

void SubmitOverlayLayerDirectly(char const* context) {
  if (!EffectShouldRun() || !passthroughLayer) {
    return;
  }

  auto overlay = GetPassthroughOverlay();
  if (!overlay) {
    return;
  }

  int32_t layerId = overlay->get_layerId();
  if (layerId == 0) {
    return;
  }

  try {
    overlay->set_enabled(true);
    overlay->__cordl_internal_set_hidden(false);

    auto pose = ::GlobalNamespace::OVRPose::get_identity();
    auto scale = ::UnityEngine::Vector3(1.0f, 1.0f, 1.0f);
    bool noDepthBufferTesting = overlay->__cordl_internal_get_noDepthBufferTesting();
    int32_t frameIndex = directOverlaySubmitFrameIndex++;
    bool submitted = overlay->SubmitLayer(false, false, noDepthBufferTesting, pose, scale, frameIndex);

    // Contextual boundaryless is allowed only for a live passthrough layer;
    // Meta's runtime may reject the request if the underlay isn't ready yet.
    if (submitted && passthroughLayer && passthroughLayer->get_enabled() &&
        passthroughLayer->get_gameObject() &&
        passthroughLayer->get_gameObject()->get_activeInHierarchy() &&
        !passthroughLayer->__cordl_internal_get_hidden()) {
      RequestBoundarySuppression(true, context);
    }

    if (directOverlaySubmitLogsRemaining > 0) {
      directOverlaySubmitLogsRemaining--;
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "direct OVROverlay SubmitLayer from %s result=%d layerId=%d noDepth=%d frame=%d logsLeft=%d", context, submitted, layerId,
                          noDepthBufferTesting, frameIndex, directOverlaySubmitLogsRemaining);
      PaperLogger.info("direct OVROverlay SubmitLayer from {} result={}, layerId={}, noDepth={}, frame={}, logsLeft={}", context, submitted, layerId, noDepthBufferTesting,
                       frameIndex, directOverlaySubmitLogsRemaining);
    }
  } catch (...) {
    if (directOverlaySubmitLogsRemaining > 0) {
      directOverlaySubmitLogsRemaining--;
      __android_log_print(ANDROID_LOG_INFO, "Transparency", "direct OVROverlay SubmitLayer from %s threw; layerId=%d logsLeft=%d", context, layerId,
                          directOverlaySubmitLogsRemaining);
      PaperLogger.warn("direct OVROverlay SubmitLayer from {} threw; layerId={}, logsLeft={}", context, layerId, directOverlaySubmitLogsRemaining);
    }
  }
}

std::string ToStdString(::StringW value) { return static_cast<std::string>(value); }

std::string ToLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return value;
}

std::string ObjectName(::UnityEngine::Object* object) {
  if (!object) {
    return {};
  }
  return ToStdString(object->get_name());
}

bool ReadEnabledConfig() {
    return getModConfig().Enabled.GetValue(); // Preserve legacy "enabled" as gameplay enable
}

float ReadFloatConfig(std::string_view key, float fallback, float minValue, float maxValue) {
    float value = fallback;
    if (key == kBrightnessConfigKey) value = getModConfig().Brightness.GetValue();
    else if (key == kContrastConfigKey) value = getModConfig().Contrast.GetValue();
    return std::clamp(value, minValue, maxValue);
}

void WriteGameplayEnabledConfig(bool value) {
    getModConfig().Enabled.SetValue(value);
}

void WriteMenuEnabledConfig(bool value) {
    getModConfig().MenuEnabled.SetValue(value);
}

void WriteFloatConfig(std::string_view key, float value) {
    if (key == kBrightnessConfigKey) getModConfig().Brightness.SetValue(value);
    else if (key == kContrastConfigKey) getModConfig().Contrast.SetValue(value);
}

std::string ToLower(std::string value);
std::string ObjectName(::UnityEngine::Object* object);

bool IsTrackedCamera(::UnityEngine::Camera* camera) {
  for (auto& state : changedCameras) {
    if (state.camera && static_cast<::UnityEngine::Camera*>(state.camera) == camera) {
      return true;
    }
  }
  return false;
}

void MakeCameraClearsTransparent(bool menuMode = false) {
  auto cameras = ::UnityEngine::Camera::get_allCameras();
  for (auto camera : cameras) {
    if (!camera) {
      continue;
    }

    if (menuMode) {
      // Overlay/UI cameras must retain their depth-only/no-clear behavior,
      // otherwise transparent clearing could erase the menu UI.
      auto flags = camera->get_clearFlags();
      if (flags == ::UnityEngine::CameraClearFlags::Depth ||
          flags == ::UnityEngine::CameraClearFlags::Nothing) continue;
      auto name = ToLower(ObjectName(camera));
      if (name.find("ui") != std::string::npos || name.find("canvas") != std::string::npos ||
          name.find("screen") != std::string::npos || name.find("overlay") != std::string::npos)
        continue;
    }
    auto* rawCamera = static_cast<::UnityEngine::Camera*>(camera);
    if (!IsTrackedCamera(rawCamera)) {
      changedCameras.push_back({camera, camera->get_clearFlags(), camera->get_backgroundColor()});
    }

    camera->set_clearFlags(::UnityEngine::CameraClearFlags::SolidColor);
    camera->set_backgroundColor({0.0f, 0.0f, 0.0f, 0.0f});
  }
}

void RestoreCameraClears() {
  for (auto& state : changedCameras) {
    if (!state.camera) {
      continue;
    }

    state.camera->set_clearFlags(state.clearFlags);
    state.camera->set_backgroundColor(state.backgroundColor);
  }
  changedCameras.clear();
}

// Extracted from EnvInfo 0.12.8's original LinkinParkEnvironment.json.
// Match existing named Transform children, not LinkinPark2's newer HUD root.
// Adjust positions only: prefab-specific rotations/scales and UI controllers stay intact.
bool LinkinParkPositionForHudPart(std::string_view name, ::UnityEngine::Vector3& out) {
  struct Part { std::string_view name; float x, y, z; };
  static constexpr Part positions[] = {
      {"EnergyPanel",        0.0f, 0.0f, 6.5f},
      {"LeftPanel",         -2.0f, 0.4f, 7.0f},
      {"RightPanel",         2.0f, 0.4f, 7.0f},
      {"ComboPanel",         0.0f, 1.303f, 0.0f},
      {"ScoreCanvas",        0.0f, 0.4f, 0.0f},
      {"MultiplierCanvas",   0.0f, 1.3f, 0.0f},
      {"SongProgressCanvas", 0.0f, 0.4f, -0.0100002289f},
  };
  for (const auto& p : positions) {
    if (p.name == name) { out = {p.x, p.y, p.z}; return true; }
  }
  return false;
}

bool IsHudRootName(std::string_view name) {
  // EnvInfo contains BasicGameHUD/NarrowGameHUD, but also LatticeHUD,
  // ColliderHUD, DaftPunkHUD, Dragons2HUD, LizzoHUDWrapper, etc.
  return ToLower(std::string(name)).find("hud") != std::string::npos;
}

bool ContainsHudAncestor(::UnityEngine::Transform* candidate, ::UnityEngine::Transform* hud) {
  for (int i = 0; candidate && i < 32; ++i) {
    if (candidate == hud) return true;
    candidate = candidate->get_parent();
  }
  return false;
}

// Campaign HUDs aren't always direct children of Environment. Preserve any
// direct environment branch containing HUD/UI descendants, not just children
// whose OWN name contains "HUD". Otherwise hiding a container also hides
// its HUD, even though the child HUD GameObject was never deactivated.
bool IsGameplayUIName(std::string_view name) {
  const std::string lower = ToLower(std::string(name));
  return lower.find("hud") != std::string::npos ||
         lower.find("canvas") != std::string::npos ||
         lower.find("score") != std::string::npos ||
         lower.find("multiplier") != std::string::npos ||
         lower.find("songprogress") != std::string::npos ||
         lower.find("energypanel") != std::string::npos ||
         lower.find("combopanel") != std::string::npos ||
         lower == "ui" || lower == "uiroot";
}

template <class Transforms>
bool ContainsGameplayUI(::UnityEngine::Transform* branch, Transforms const& transforms) {
  if (!branch) return false;
  if (IsGameplayUIName(ObjectName(branch))) return true;
  for (auto item : transforms) {
    if (!item || !IsGameplayUIName(ObjectName(item))) continue;
    if (ContainsHudAncestor(item, branch)) return true;
  }
  return false;
}

bool AlreadyModifiedHudTransform(::UnityEngine::Transform* transform) {
  for (auto& state : modifiedHudTransforms) {
    if (state.transform && static_cast<::UnityEngine::Transform*>(state.transform) == transform) return true;
  }
  return false;
}

void MoveHudPart(::UnityEngine::Transform* transform, ::UnityEngine::Vector3 position) {
  if (!transform) return;
  if (!AlreadyModifiedHudTransform(transform)) {
    modifiedHudTransforms.push_back({transform, transform->get_localPosition()});
  }
  transform->set_localPosition(position);
}

void RestoreHudLayout() {
  for (auto& state : modifiedHudTransforms) {
    if (state.transform) state.transform->set_localPosition(state.originalPosition);
  }
  modifiedHudTransforms.clear();
}

// Runtime TrackLaneRing components identify real environment rings regardless
// of their instantiated names or parents. EnvInfo 0.12.8 lists DefaultEnvironment
// rings at GameCore, but Quest may reparent or spawn them after level startup.
// Never disable TrackLaneRingsManager or any arbitrary GameCore renderers.
void HideGameplayTrackLaneRings() {
  if (!inLevel || !EffectShouldRun() || !RingScanWindowOpen()) return;
  if (!ringScanWindowStarted) {
    ringScanWindowStart = std::chrono::steady_clock::now();
    ringScanWindowStarted = true;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "TRACK_RING_WINDOW first scan started session=%d", gameplaySessionId);
  }
  auto rings = ::UnityEngine::Object::FindObjectsOfType<::GlobalNamespace::TrackLaneRing*>(true);
  int detected = 0;
  int active = 0;
  int hidden = 0;
  for (auto ring : rings) {
    if (!ring) continue;
    ++detected;
    auto go = ring->get_gameObject();
    if (!go) continue;
    auto tr = go->get_transform();
    if (ringScanPathLogBudget > 0 && tr) {
      --ringScanPathLogBudget;
      auto parent = tr->get_parent();
      const std::string name = ObjectName(go);
      const std::string parentName = ObjectName(parent);
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "TRACK_RING path=%s/%s activeSelf=%d activeHierarchy=%d",
                          parentName.c_str(), name.c_str(), go->get_activeSelf(),
                          go->get_activeInHierarchy());
    }
    if (!go->get_activeSelf()) continue;
    ++active;
    bool tracked = false;
    for (auto existing : hiddenSceneObjects) {
      if (existing && existing.operator->() == static_cast<::UnityEngine::GameObject*>(go)) {
        tracked = true;
        break;
      }
    }
    if (!tracked) hiddenSceneObjects.push_back(go);
    go->SetActive(false);
    ++hidden;
  }
  if (hidden || ringScanLogBudget > 0) {
    if (ringScanLogBudget > 0) --ringScanLogBudget;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "TRACK_RING_SCAN detected=%d active=%d hidden=%d tick=%d",
                        detected, active, hidden, ringScanTick);
  }
}

// Alpha.3 preserves all GridEnvironment GameObjects, animation/event/FloatFX
// controllers. Suppress the MeshRenderers and TubeBloomPrePassLight colors.
// Exact root names are verified against EnvInfo 0.12.8.
//
// Searches are bounded to three setup passes per scene load, never per-frame.
std::string GridCubePath(::UnityEngine::Transform* item) {
  std::string path;
  for (int depth = 0; item && depth < 12; ++depth, item = item->get_parent()) {
    auto name = ObjectName(item);
    path = name + (path.empty() ? "" : "/" + path);
  }
  return path;
}

// EnvInfo 0.12.8: six direct children of GridEnvironment/Environment,
// at sibling indices 25-30. Only these exact roots are suppressed.
enum class GridCubeSide { None, Left, Right, Front };

GridCubeSide GridCubeGroupSide(::UnityEngine::Transform* item) {
  // Require a verified root's direct Environment child, rather than
  // matching generic Cube names in unrelated player/gameplay objects.
  for (int depth = 0; item && depth < 32; ++depth, item = item->get_parent()) {
    auto parent = item->get_parent();
    if (!parent || ObjectName(parent) != "Environment") continue;
    const auto name = ObjectName(item);
    if (name == "Cube2dLeft" || name == "Cube2dLeftTP_Variant")
      return GridCubeSide::Left;
    if (name == "Cube2dRight" || name == "Cube2dRightTP_Variant")
      return GridCubeSide::Right;
    if (name == "Cube2dFront" || name == "Cube2dFrontTP_Variant")
      return GridCubeSide::Front;
    return GridCubeSide::None;
  }
  return GridCubeSide::None;
}

bool IsTrackedGridCubeRenderer(::UnityEngine::Renderer* renderer) {
  if (!renderer) return false;
  for (auto& entry : gridCubeRenderers)
    if (entry.renderer &&
        static_cast<::UnityEngine::Renderer*>(entry.renderer) == renderer) return true;
  return false;
}

void ClearGridCubeRendererReferences(char const* reason) {
  // Called only after the old scene has unloaded / during replacement.
  // Never access a Unity object that might have been destroyed by unloading.
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "GRID_CUBE reset refs reason=%s tracked=%zu blockedEnable=%d",
                      reason, gridCubeRenderers.size(), gridCubeEnableSuppressed);
  gridCubeRenderers.clear();
  gridCubeScanNumber = 0;
  gridCubeScanBudget = 3;
  gridCubeLogBudget = 60;
  gridCubeEnableSuppressed = 0;
  gridCubeGroupsLeft = gridCubeGroupsRight = gridCubeGroupsFront = 0;
}

void RestoreGridCubeVisuals(bool sceneAlreadyUnloaded) {
  if (gridCubeRenderers.empty()) return;
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "GRID_CUBE restore tracked=%zu sceneUnloaded=%d blockedEnable=%d",
                      gridCubeRenderers.size(), sceneAlreadyUnloaded, gridCubeEnableSuppressed);
  if (!sceneAlreadyUnloaded) {
    restoringGridCubeRenderers = true;
    for (auto& entry : gridCubeRenderers)
      if (entry.renderer)
        entry.renderer->set_enabled(entry.originallyEnabled);
    restoringGridCubeRenderers = false;
  }
  gridCubeRenderers.clear();
}


// The six roots contain gameplay/lighting controllers. Destroying them
// prevents GridEnvironment from starting. Keep controllers alive and suppress
// the TubeBloomPrePassLight visual payload instead.
int SuppressGridCubeBloom() {
  if (!inLevel || !gridEnvironmentActive || !EffectShouldRun()) return 0;
  int suppressed = 0;
  auto lights = ::UnityEngine::Object::FindObjectsOfType<::GlobalNamespace::TubeBloomPrePassLightWithId*>(true);
  for (auto light : lights) {
    if (!light || GridCubeGroupSide(light->get_transform()) == GridCubeSide::None) continue;
    auto bloom = light->__cordl_internal_get__tubeBloomPrePassLight();
    if (!bloom) continue;
    auto color = bloom->get_color();
    if (color.a <= 0.0f) continue;
    color.a = 0.0f;
    bloom->set_color(color);
    bloom->Refresh();
    ++suppressed;
  }
  return suppressed;
}

void HideGridCubeVisuals() {
  if (!inLevel || !gridEnvironmentActive || !EffectShouldRun() ||
      gridCubeScanBudget <= 0) return;
  --gridCubeScanBudget;
  ++gridCubeScanNumber;
  int bloomSuppressed = SuppressGridCubeBloom();
  int discovered = 0, newlyTracked = 0, newlyDisabled = 0;

  // Diagnostic paths for GRID-01. We log the actual scene objects rather
  // than assuming that the variant names end in TP.
  if (gridCubeScanNumber == 1) {
    auto transforms = ::UnityEngine::Object::FindObjectsOfType<::UnityEngine::Transform*>(true);
    for (auto item : transforms) {
      if (!item || gridCubeLogBudget <= 0) continue;
      const auto name = ToLower(ObjectName(item));
      if (name.find("cube") == std::string::npos) continue;
      --gridCubeLogBudget;
      const std::string path = GridCubePath(item);
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "GRID_CUBE_PROBE path=%s active=%d",
                          path.c_str(), item->get_gameObject()->get_activeInHierarchy());
    }
  }

  auto renderers = ::UnityEngine::Object::FindObjectsOfType<::UnityEngine::Renderer*>(true);
  for (auto renderer : renderers) {
    if (!renderer) continue;
    auto go = renderer->get_gameObject();
    if (!go) continue;
    auto transform = go->get_transform();
    const auto side = GridCubeGroupSide(transform);
    if (side == GridCubeSide::None) continue;
    ++discovered;
    if (IsTrackedGridCubeRenderer(renderer)) continue;
    gridCubeRenderers.push_back({renderer, renderer->get_enabled()});
    ++newlyTracked;
    if (side == GridCubeSide::Left) ++gridCubeGroupsLeft;
    if (side == GridCubeSide::Right) ++gridCubeGroupsRight;
    if (side == GridCubeSide::Front) ++gridCubeGroupsFront;
    if (renderer->get_enabled()) {
      renderer->set_enabled(false);
      ++newlyDisabled;
    }
    if (gridCubeLogBudget > 0) {
      --gridCubeLogBudget;
      const std::string path = GridCubePath(transform);
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "GRID_CUBE_VISUAL side=%d path=%s originalEnabled=%d",
                          static_cast<int>(side), path.c_str(),
                          gridCubeRenderers.back().originallyEnabled);
    }
  }
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "GRID_CUBE_SCAN pass=%d discovered=%d newlyTracked=%d newlyDisabled=%d bloomSuppressed=%d total=%zu left=%d right=%d front=%d remaining=%d",
                      gridCubeScanNumber, discovered, newlyTracked, newlyDisabled, bloomSuppressed,
                      gridCubeRenderers.size(), gridCubeGroupsLeft, gridCubeGroupsRight,
                      gridCubeGroupsFront, gridCubeScanBudget);
}

// End of GridEnvironment alpha.3 renderer lifecycle.

// The Environment child containing a GameHUD is the scene's actual environment
// root in EnvInfo. This deliberately avoids manipulating unrelated gameplay
// hierarchy objects or every GameObject named Environment globally.

void ApplyEnvironmentAndHudLayout() {
  const auto scanStarted = std::chrono::steady_clock::now();
  using Transform = ::UnityEngine::Transform;
  auto transforms = ::UnityEngine::Object::FindObjectsOfType<Transform*>(true);

  // One hierarchy snapshot per cleanup. The old implementation searched every
  // Transform for every HUD descendant and again for every environment child.
  // That O(N^2) work caused large hitches during Solo and Party level entry.
  std::unordered_map<Transform*, std::vector<Transform*>> children;
  std::unordered_map<Transform*, std::string> names;
  std::unordered_set<Transform*> uiContainingBranches;
  std::vector<Transform*> hudCandidates;
  std::vector<Transform*> environmentRoots;
  children.reserve(transforms.size());
  names.reserve(transforms.size());
  int namedEnvironment = 0, namedFloor = 0, namedTutorial = 0;

  for (auto transform : transforms) {
    if (!transform) continue;
    const auto name = ObjectName(transform);
    names.emplace(transform, name);
    children[transform->get_parent()].push_back(transform);
    if (IsHudRootName(name)) hudCandidates.push_back(transform);
    if (name == "Environment") { environmentRoots.push_back(transform); ++namedEnvironment; }
    if (name == "Floor") ++namedFloor;
    if (name == "TutorialEnvironment") ++namedTutorial;
    if (IsGameplayUIName(name)) {
      // Equivalent to ContainsGameplayUI(), but mark each ancestor once rather
      // than scanning the complete scene for each environment branch.
      auto ancestor = transform;
      for (int depth = 0; ancestor && depth < 32; ++depth) {
        uiContainingBranches.insert(ancestor);
        ancestor = ancestor->get_parent();
      }
    }
  }

  const auto nameOf = [&names](Transform* transform) -> std::string const& {
    static const std::string empty;
    if (!transform) return empty;
    auto it = names.find(transform);
    return it == names.end() ? empty : it->second;
  };
  const auto childrenOf = [&children](Transform* parent) -> std::vector<Transform*> const& {
    static const std::vector<Transform*> empty;
    auto it = children.find(parent);
    return it == children.end() ? empty : it->second;
  };

  if (gridEnvironmentName == "TutorialEnvironment" && tutorialDiagnosticBudget > 0) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "TUTORIAL_DIAG scan transforms=%zu environmentRoots=%d floorObjects=%d tutorialRoots=%d",
                        transforms.size(), namedEnvironment, namedFloor, namedTutorial);
  }

  int hudRoots = 0, hudParts = 0, objectsHidden = 0;
  for (auto candidate : hudCandidates) {
    auto environment = candidate->get_parent();
    bool nestedWithinAnotherHud = false;
    for (int depth = 0; environment && depth < 20 &&
                         nameOf(environment) != "Environment"; ++depth) {
      if (IsHudRootName(nameOf(environment))) nestedWithinAnotherHud = true;
      environment = environment->get_parent();
    }
    if (!environment || nestedWithinAnotherHud) continue;
    ++hudRoots;

    // Every HUD root is at the origin, including FlyingGameHUD. Preserve its
    // scene-specific child layout, which handles 90/360-degree HUD rotation.
    MoveHudPart(candidate, {0.0f, 0.0f, 0.0f});
    if (nameOf(candidate) != "FlyingGameHUD") {

      // Visit only this HUD subtree, not every Transform in the scene.
      std::vector<Transform*> pending;
      for (auto child : childrenOf(candidate)) pending.push_back(child);
      while (!pending.empty()) {
        auto item = pending.back();
        pending.pop_back();
        const auto& name = nameOf(item);
        ::UnityEngine::Vector3 pos;
        if (name.find("GameHUD") != std::string::npos) {
          MoveHudPart(item, {0.0f, 0.0f, 0.0f});
        } else if (LinkinParkPositionForHudPart(name, pos)) {
          MoveHudPart(item, pos);
          ++hudParts;
        }
        for (auto child : childrenOf(item)) pending.push_back(child);
      }
    }

    // Vanilla panel BGs do not reliably render when enabled in all
    // environments, so do not clone or rescale them. Hide the existing BG
    // objects using reversible gameplay cleanup. Leave Top and HUD UI intact.
    int hiddenHudBackgrounds = 0;
    std::vector<Transform*> backgroundStack{candidate};
    while (!backgroundStack.empty()) {
      auto item = backgroundStack.back();
      backgroundStack.pop_back();
      if (nameOf(item) == "BG") {
        const auto& parentName = nameOf(item->get_parent());
        if (parentName == "EnergyPanel" || parentName == "LeftPanel" ||
            parentName == "RightPanel") {
          auto backgroundObject = item->get_gameObject();
          if (backgroundObject && backgroundObject->get_activeSelf()) {
            hiddenSceneObjects.push_back(backgroundObject);
            backgroundObject->SetActive(false);
            ++hiddenHudBackgrounds;
            ++objectsHidden;
          }
        }
      }
      for (auto child : childrenOf(item)) backgroundStack.push_back(child);
    }
    if (hiddenHudBackgrounds) {
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "HUD_BG hidden=%d scene=%s",
                          hiddenHudBackgrounds, gridEnvironmentName.c_str());
    }

    static constexpr std::array<std::string_view, 6> keep = {
        "SceneSetup", "DecoratorContext", "LightWithIdManager",
        "FakeMirrorSettings", "FakeMirrorObjectsInstaller", "ShaderWarmup"};
    for (auto child : childrenOf(environment)) {
      if (child == candidate) continue;
      const auto& name = nameOf(child);
      if (std::find(keep.begin(), keep.end(), std::string_view(name)) != keep.end() ||
          uiContainingBranches.count(child) != 0) {
        continue;
      }
      auto gameObject = child->get_gameObject();
      if (!gameObject || !gameObject->get_activeSelf()) continue;
      gameObject->SetActive(false);
      hiddenSceneObjects.push_back(gameObject);
      ++objectsHidden;
    }
  }

  // The built-in tutorial has no ordinary Environment/GameHUD relationship.
  // Preserve its interactive/mirror branches, hiding only tested decorations.
  const bool tutorialByScene = gridEnvironmentName == "TutorialEnvironment";
  for (auto tutorialRoot : environmentRoots) {
    bool hasBackColumns = false, hasFloor = false, hasPlayersPlace = false;
    Transform* floorTransform = nullptr;
    const auto& directChildren = childrenOf(tutorialRoot);
    for (auto child : directChildren) {
      const auto& name = nameOf(child);
      if (name == "BackColumns") hasBackColumns = true;
      else if (name == "Floor") { hasFloor = true; floorTransform = child; }
      else if (name == "PlayersPlace") hasPlayersPlace = true;
    }
    const bool tutorialByHierarchy = hasFloor && hasBackColumns && hasPlayersPlace;
    if (!hasFloor || (!tutorialByScene && !tutorialByHierarchy)) {
      if (tutorialByScene && tutorialCleanupLogBudget > 0) {
        --tutorialCleanupLogBudget;
        __android_log_print(ANDROID_LOG_WARN, "Transparency",
                            "TUTORIAL_CLEANUP_PROBE skipped root children=%zu floor=%d backColumns=%d playersPlace=%d scene=%s",
                            directChildren.size(), hasFloor, hasBackColumns, hasPlayersPlace,
                            gridEnvironmentName.c_str());
      }
      continue;
    }
    int tutorialHidden = 0;
    int tutorialPreserved = 0;
    static constexpr std::array<std::string_view, 9> tutorialKeep = {
        "SceneSetup", "DecoratorContext", "Floor", "LightWithIdManager",
        "FakeMirrorSettings", "BakedReflectionProbeInstaller",
        "FakeMirrorObjectsInstaller", "SmallTrackLaneRings", "PlayersPlace"};
    for (auto child : directChildren) {
      const auto& name = nameOf(child);
      if (std::find(tutorialKeep.begin(), tutorialKeep.end(), std::string_view(name)) != tutorialKeep.end() ||
          uiContainingBranches.count(child) != 0) {
        ++tutorialPreserved;
        continue;
      }
      auto go = child->get_gameObject();
      if (!go || !go->get_activeSelf()) continue;
      hiddenSceneObjects.push_back(go);
      go->SetActive(false);
      ++tutorialHidden;
      if (tutorialCleanupLogBudget > 0)
        __android_log_print(ANDROID_LOG_INFO, "Transparency",
                            "TUTORIAL_CLEANUP_HIDE object=%s", name.c_str());
    }
    if (floorTransform) {
      for (auto floorChild : childrenOf(floorTransform)) {
        if (nameOf(floorChild) != "Construction") continue;
        auto go = floorChild->get_gameObject();
        if (go && go->get_activeSelf()) {
          hiddenSceneObjects.push_back(go);
          go->SetActive(false);
          ++tutorialHidden;
        }
      }
    }
    if (tutorialCleanupLogBudget > 0) {
      --tutorialCleanupLogBudget;
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "TUTORIAL_CLEANUP scene=%s byScene=%d byHierarchy=%d hidden=%d preserved=%d children=%zu floor=mirror-only",
                          gridEnvironmentName.c_str(), tutorialByScene,
                          tutorialByHierarchy, tutorialHidden, tutorialPreserved, directChildren.size());
    }
    break;
  }
  HideGridCubeVisuals();
  HideGameplayTrackLaneRings();

  if (!hudRoots) {
    static int missingHudRootWarnings = 3;
    if (missingHudRootWarnings-- > 0)
      PaperLogger.warn("No Environment HUD root located; scene objects were not deactivated in this pass (no legacy renderer fallback).");
  }
  if ((hudRoots || objectsHidden) && (objectsHidden || hudParts)) {
    PaperLogger.info("Environment cleanup: HUD roots={}, positioned={}, deactivated top-level objects={}",
                     hudRoots, hudParts, objectsHidden);
  }
  const auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::steady_clock::now() - scanStarted).count();
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LEVEL_CLEANUP_TIMING session=%d scene=%s transforms=%zu hudRoots=%d hidden=%d elapsedUs=%lld",
                      gameplaySessionId, gridEnvironmentName.c_str(), transforms.size(),
                      hudRoots, objectsHidden, static_cast<long long>(elapsedUs));
}

void RestoreHiddenSceneObjects() {
  // Objects may be destroyed when leaving a level. UnityW handles null checks.
  for (auto it = hiddenSceneObjects.rbegin(); it != hiddenSceneObjects.rend(); ++it) {
    if (*it) (*it)->SetActive(true);
  }
  hiddenSceneObjects.clear();
}

// EnvInfo 0.12.8 documents gameplay environments only, not the main menu.
// Restrict removal to names that identify individual decorative objects, and
// never disable a UI/Logo subtree or a structural menu root. Unknown candidates
// are logged so a later Quest scene dump can refine the allowlist.
bool IsProtectedMenuHierarchy(::UnityEngine::Transform* item) {
  for (int depth = 0; item && depth < 32; ++depth, item = item->get_parent()) {
    const auto name = ToLower(ObjectName(item));
    if (name.find("logo") != std::string::npos ||
        name.find("canvas") != std::string::npos ||
        name.find("screen") != std::string::npos ||
        name.find("button") != std::string::npos ||
        name.find("panel") != std::string::npos ||
        name.find("flowcoordinator") != std::string::npos ||
        name.find("viewcontroller") != std::string::npos ||
        name.find("settings") != std::string::npos ||
        name == "ui" || name == "uiroot") return true;
  }
  return false;
}

// The initial diagnostic scanner remains available (MENU_PROBE messages).
// Do not change its filtering: it is useful for comparing Quest 1.45.3 with
// the PC 1.44.1 hierarchy used to identify the menu decoration paths.
bool MenuObjectAlreadyHidden(::UnityEngine::GameObject* object) {
  for (auto& tracked : hiddenMenuObjects)
    if (tracked && tracked.operator->() == object) return true;
  return false;
}

std::string MenuObjectPath(::UnityEngine::Transform* item) {
  std::string path;
  for (int depth = 0; item && depth < 32; ++depth, item = item->get_parent()) {
    std::string name = ObjectName(item);
    path = path.empty() ? name : name + "/" + path;
  }
  return path;
}

bool IsMenuEnvironmentCorePath(std::string_view path) {
  return path == "Wrapper/MenuEnvironmentCore";
}

bool IsTestedMenuCleanupPath(std::string_view path) {
  static constexpr std::array<std::string_view, 7> targets = {
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/MenuFogRing",
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BackgroundGradient",
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BasicMenuGround",
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/Notes",
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/PileOfNotes",
      "Wrapper/MenuEnvironmentCore",
      "Wrapper/MenuCore/Origin/MenuMainCamera/DustPS",
  };
  return std::find(targets.begin(), targets.end(), path) != targets.end();
}

// Diagnostic only: capture active Quest menu geometry *before* hiding the
// tested decoration objects. Never scan from a GL render hook.
std::string MenuShortPath(::UnityEngine::Transform* item) {
  std::string path;
  for (int depth = 0; item && depth < 7; ++depth, item = item->get_parent()) {
    std::string name = ObjectName(item);
    path = path.empty() ? name : name + "/" + path;
  }
  return path;
}

void DumpMenuGeometryOnce() {
  if (menuHierarchyDumped || inLevel || !inMainMenu || !menuPassthroughEnabled) return;
  menuHierarchyDumped = true;

  auto renderers = ::UnityEngine::Object::FindObjectsOfType<::UnityEngine::Renderer*>(true);
  int total = 0, likelyTotal = 0, likelyPrinted = 0, otherPrinted = 0;
  // Two passes keep relevant-looking menu objects first, even if the scene
  // contains a large number of unrelated renderer components.
  for (int pass = 0; pass < 2; ++pass) {
    for (auto renderer : renderers) {
      if (!renderer || !renderer->get_enabled()) continue;
      auto go = renderer->get_gameObject();
      if (!go || !go->get_activeInHierarchy()) continue;
      auto tr = go->get_transform();
      if (!tr || IsProtectedMenuHierarchy(tr)) continue;

      const std::string path = MenuShortPath(tr);
      const std::string lower = ToLower(path);
      bool likely = lower.find("menu") != std::string::npos ||
                    lower.find("environment") != std::string::npos ||
                    lower.find("floor") != std::string::npos ||
                    lower.find("note") != std::string::npos ||
                    lower.find("sky") != std::string::npos ||
                    lower.find("star") != std::string::npos ||
                    lower.find("background") != std::string::npos ||
                    lower.find("particle") != std::string::npos ||
                    lower.find("effect") != std::string::npos;
      if (pass == 0) { ++total; if (likely) ++likelyTotal; }
      if (pass == 0 && !likely) continue;
      if (pass == 1 && likely) continue;
      if (pass == 0 && likelyPrinted >= 240) continue;
      if (pass == 1 && otherPrinted >= 160) continue;

      __android_log_print(ANDROID_LOG_INFO, "Transparency", "MENU_PROBE %s path=%s",
                          likely ? "LIKELY" : "OTHER", path.c_str());
      if (pass == 0) ++likelyPrinted; else ++otherPrinted;
    }
  }
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "MENU_PROBE SUMMARY totalRenderers=%d likely=%d loggedLikely=%d loggedOther=%d",
                      total, likelyTotal, likelyPrinted, otherPrinted);
}

// Cache a standalone copy of the exact MenuFeet object, not the surrounding
// MenuEnvironmentCore or other menu decoration branches. A dormant persistent
// clone keeps its original mesh/materials even when the menu scene unloads.
void CacheGameplayMenuFeet() {
  // Reacquire the ORIGINAL on each newly loaded menu scene. The persistent
  // gameplay clone survives scene loads, but its source does not.
  if (menuFeetSourceTransform || menuFeetSearchBudget <= 0) return;
  auto source = ::UnityEngine::GameObject::Find(::StringW("MenuFeet"));
  if (!source) {
    // Inactive parents can hide the source from GameObject.Find. This fallback
    // scan has a strict budget and never runs on the rendering thread.
    --menuFeetSearchBudget;
    auto transforms =
        ::UnityEngine::Object::FindObjectsOfType<::UnityEngine::Transform*>(true);
    for (auto t : transforms) {
      if (t && ObjectName(t) == "MenuFeet") {
        source = t->get_gameObject();
        break;
      }
    }
  }
  if (!source) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "MENU_FEET source not yet found; attemptsLeft=%d",
                        menuFeetSearchBudget);
    return;
  }
  menuFeetSourceTransform = source->get_transform();
  if (gameplayMenuFeetCopy) return; // already have an isolated persistent clone
  // Clone only MenuFeet. Remove build/version UI and adjust the Feet markers
  // in the gameplay copy without touching the original menu hierarchy.
  auto copy = ::UnityEngine::Object::Instantiate<::UnityEngine::GameObject*>(
      static_cast<::UnityEngine::GameObject*>(source));
  if (!copy) {
    __android_log_print(ANDROID_LOG_WARN, "Transparency",
                        "MENU_FEET failed to instantiate standalone gameplay copy");
    return;
  }
  copy->SetActive(false);
  copy->set_name(::StringW("SeeThroughGameplayMenuFeet"));
  auto copyTransform = copy->get_transform();
  if (copyTransform && menuFeetSourceTransform) {
    // The copy has no parent; preserve the source's apparent scene scale.
    copyTransform->set_position(menuFeetSourceTransform->get_position());
    copyTransform->set_rotation(menuFeetSourceTransform->get_rotation());
    copyTransform->set_localScale(menuFeetSourceTransform->get_lossyScale());
    std::vector<::UnityEngine::Transform*> stack{copyTransform};
    int excluded = 0;
    while (!stack.empty()) {
      auto node = stack.back();
      stack.pop_back();
      if (node != static_cast<::UnityEngine::Transform*>(copyTransform)) {
        const std::string name = ObjectName(node);
        const std::string lower = ToLower(name);
        // These four fields are real Quest 1.45.3 children of MenuFeet.
        // Also catch any other explicitly version/build-number-named labels.
        if (name == "PlatformId" || name == "BuildId" ||
            name == "BuildLabel" ||
            lower.find("version") != std::string::npos ||
            lower.find("buildnumber") != std::string::npos) {
          auto excludedObject = node->get_gameObject();
          if (excludedObject) {
            excludedObject->SetActive(false);
            ::UnityEngine::Object::Destroy(excludedObject);
            ++excluded;
          }
          continue; // Removing a metadata parent also removes its children.
        }
        // The game prefab uses Y=0.005 for its "Feet" marker children.
        // Place these on Y=0 without altering X/Z or their other descendants.
        if (name == "Feet" || name.starts_with("Feet (")) {
          auto position = node->get_localPosition();
          position.y = 0.0f;
          node->set_localPosition(position);
        }
      }
      for (int i = 0, n = node->get_childCount(); i < n; ++i) {
        auto child = node->GetChild(i);
        if (child) stack.push_back(child);
      }
    }
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "MENU_FEET gameplay clone created metadataSubtreesRemoved=%d",
                        excluded);
  }
  ::UnityEngine::Object::DontDestroyOnLoad(copy);
  gameplayMenuFeetCopy = copy;
}

void SetGameplayMenuFeetVisible(bool visible) {
  if (!gameplayMenuFeetCopy) return;
  if (gameplayMenuFeetCopy->get_activeSelf() != visible) {
    gameplayMenuFeetCopy->SetActive(visible);
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "MENU_FEET gameplayCopy visible=%d", visible);
  }
}

// The menu cleanup allowlist can hide an ancestor of MenuFeet (not just the
// MenuFeet object itself). Temporarily detach the ORIGINAL to the safe menu
// Wrapper, keeping its world transform unchanged. No other child comes along.
void PreserveOriginalMenuFeet() {
  if (!menuFeetSourceTransform || menuFeetSourceReparented) return;
  auto source = static_cast<::UnityEngine::Transform*>(menuFeetSourceTransform);
  bool wouldBeHidden = false;
  for (auto ancestor = source->get_parent(); ancestor;
       ancestor = ancestor->get_parent()) {
    if (IsTestedMenuCleanupPath(MenuObjectPath(ancestor))) {
      wouldBeHidden = true;
      break;
    }
  }
  if (!wouldBeHidden) return;
  auto wrapper = ::UnityEngine::GameObject::Find(::StringW("Wrapper"));
  if (!wrapper || !wrapper->get_transform()) {
    __android_log_print(ANDROID_LOG_WARN, "Transparency",
                        "MENU_FEET cannot protect source: menu Wrapper unavailable");
    return;
  }
  menuFeetOriginalParent = source->get_parent();
  source->SetParent(wrapper->get_transform(), true);
  menuFeetSourceReparented = true;
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "MENU_FEET protected original from parent scene cleanup");
}

void RestoreOriginalMenuFeetParent() {
  if (menuFeetSourceReparented && menuFeetSourceTransform &&
      menuFeetOriginalParent) {
    menuFeetSourceTransform->SetParent(menuFeetOriginalParent, true);
  }
  menuFeetSourceReparented = false;
  menuFeetOriginalParent = nullptr;
}

void ApplyMenuDecorationsCleanup() {
  // A failed-results override explicitly requests passthrough for this panel.
  // Only clean previously tested menu paths while it is visible/fading.
  if (inLevel || !inMainMenu ||
      !(menuPassthroughEnabled || failureResultsHoldActive ||
        failureResultsFadeActive)) return;
  CacheGameplayMenuFeet();
  PreserveOriginalMenuFeet();
  DumpMenuGeometryOnce();
  const auto transforms = ::UnityEngine::Object::FindObjectsOfType<::UnityEngine::Transform*>(true);
  int disabled = 0;
  std::array<bool, 7> seen{};
  static constexpr std::array<std::string_view, 7> targets = {
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/MenuFogRing",
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BackgroundGradient",
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/BasicMenuGround",
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/Notes",
      "Wrapper/MenuEnvironmentManager/DefaultMenuEnvironment/PileOfNotes",
      "Wrapper/MenuEnvironmentCore",
      "Wrapper/MenuCore/Origin/MenuMainCamera/DustPS",
  };
  for (auto item : transforms) {
    if (!item) continue;
    // Most Transform objects are UI or gameplay systems. Check the leaf name
    // first; building full paths for every Transform would be expensive on Quest.
    const std::string leafName = ObjectName(item);
    if (leafName != "MenuFogRing" && leafName != "BackgroundGradient" &&
        leafName != "BasicMenuGround" && leafName != "Notes" &&
        leafName != "PileOfNotes" && leafName != "MenuEnvironmentCore" &&
        leafName != "DustPS") continue;
    if (IsProtectedMenuHierarchy(item)) continue;
    const std::string path = MenuObjectPath(item);
    if (!IsTestedMenuCleanupPath(path)) continue;
    auto match = std::find(targets.begin(), targets.end(), std::string_view(path));
    if (match != targets.end()) seen[match - targets.begin()] = true;
    auto go = item->get_gameObject();
    if (!go || !go->get_activeSelf() || MenuObjectAlreadyHidden(go)) continue;
    // Original inactive state is preserved by only tracking activeSelf=true.
    // Logo/GlowLines, fireworks, avatar systems, BSML and SiraUtil are untouched.
    hiddenMenuObjects.push_back(go);
    go->SetActive(false);
    ++disabled;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "MENU_CLEANUP disabled path=%s", path.c_str());
    PaperLogger.info("MENU_CLEANUP disabled path={}", path);
  }
  if (disabled) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "MENU_CLEANUP summary disabled=%d tracked=%zu", disabled, hiddenMenuObjects.size());
  }
  // Only report absent paths during the first diagnostic pass, to avoid spam.
  // Differences between PC and Quest hierarchy do not trigger name-only hiding.
  if (menuDiscoveryLogBudget > 0) {
    for (size_t i = 0; i < targets.size(); ++i) {
      if (!seen[i]) {
        __android_log_print(ANDROID_LOG_INFO, "Transparency", "MENU_CLEANUP path missing: %s", targets[i].data());
        --menuDiscoveryLogBudget;
      }
    }
    menuDiscoveryLogBudget = 0;
  }
}

// Before gameplay, leave MenuEnvironmentCore hidden to prevent menu fog and
// other menu visuals from leaking into vanilla level scenery. All other menu
// decorations restore immediately. The core is restored on exit or menu return.
void RestoreHiddenMenuObjects(bool deferMenuCore = false) {
  std::vector<::UnityW<::UnityEngine::GameObject>> deferred;
  int restored = 0;
  for (auto it = hiddenMenuObjects.rbegin(); it != hiddenMenuObjects.rend(); ++it) {
    if (!*it) continue; // Scene objects can be destroyed during transitions.
    if (deferMenuCore && IsMenuEnvironmentCorePath(MenuObjectPath((*it)->get_transform()))) {
      deferred.push_back(*it);
      continue;
    }
    (*it)->SetActive(true);
    ++restored;
  }
  hiddenMenuObjects.swap(deferred);
  if (!deferMenuCore && !inLevel) RestoreOriginalMenuFeetParent();
  if (restored || !hiddenMenuObjects.empty()) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "MENU_CLEANUP restore restored=%d deferred=%zu",
                        restored, hiddenMenuObjects.size());
  }
}

void SetOvrManagerPassthroughEnabled(bool enabled) {
  if (!enabled && !ovrManagerPassthroughRequested) {
    return;
  }

  bool targetState = enabled;
  auto manager = FindOvrManager();
  bool hasManager = manager;
  if (manager) {
    if (enabled && !ovrManagerStateCaptured) {
      originalOvrManagerPassthroughEnabled = manager->__cordl_internal_get_isInsightPassthroughEnabled();
      ovrManagerStateCaptured = true;
    } else if (!enabled && ovrManagerStateCaptured) {
      targetState = originalOvrManagerPassthroughEnabled;
    }
    manager->__cordl_internal_set_isInsightPassthroughEnabled(targetState);
  }

  // The 1.40.6 eye-FOV premultiplied-alpha accessors are absent in 1.45.3.
  // Keep the OVRManager passthrough request and transparent camera clearing.
  ::GlobalNamespace::OVRManager::UpdateInsightPassthrough(targetState);
  ovrManagerPassthroughRequested = enabled;
  if (!ovrManagerTargetLogged || lastOvrManagerTarget != targetState) {
    ovrManagerTargetLogged = true;
    lastOvrManagerTarget = targetState;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "OVRManager passthrough target=%d manager=%d original=%d",
                        targetState, hasManager, originalOvrManagerPassthroughEnabled);
    PaperLogger.info("OVRManager passthrough target={}, manager={}, original={}",
                     targetState, hasManager, originalOvrManagerPassthroughEnabled);
  }
  if (!enabled) {
    ovrManagerStateCaptured = false;
  }
}

void SetPassthroughVisible(bool visible) {
  // Restore normal boundary before tearing down passthrough; even a protected
  // map or an early scene exit must never leave suppression requested.
  if (!visible) RequestBoundarySuppression(false, "SetPassthroughVisibleOff");
  SetOvrManagerPassthroughEnabled(visible);

  if (!passthroughLayer) {
    PublishPassthroughForScene(false);
    return;
  }

  passthroughLayer->__cordl_internal_set_hidden(!visible);
  auto gameObject = passthroughLayer->get_gameObject();
  if (gameObject) {
    gameObject->SetActive(visible);
  }

  if (visible) {
    passthroughLayer->set_enabled(true);
    AttachCameraRigIfAvailable();
    ApplyPassthroughVisualStyle();
    passthroughLayer->SyncToOverlay();
    passthroughLayer->LateUpdate();

    auto overlay = passthroughLayer->__cordl_internal_get_passthroughOverlay();
    if (overlay) {
      overlay->set_enabled(true);
      overlay->__cordl_internal_set_hidden(false);
    }

    TryCreateOverlayLayerDirectly("SetPassthroughVisible");
    SubmitOverlayLayerDirectly("SetPassthroughVisible");
  }
  // Reflect both the current scene's menu/gameplay/map policy and the
  // requested visibility of an existing SeeThrough layer. A config toggle
  // alone is NOT evidence that passthrough is enabled for this scene.
  PublishPassthroughForScene(visible && EffectShouldRun());
}

void ForcePassthroughLayerLifecycleOnce() {
  if (!passthroughLayer || passthroughLayerLifecycleForced) {
    return;
  }

  passthroughLayerLifecycleForced = true;
  LogPassthroughLayerState("before forced passthrough lifecycle", true);

  auto gameObject = passthroughLayer->get_gameObject();
  if (gameObject) {
    gameObject->SetActive(true);
  }

  passthroughLayer->set_enabled(true);
  AttachCameraRigIfAvailable();
  if (!passthroughLayer->__cordl_internal_get_passthroughOverlay()) {
    passthroughLayer->Awake();
  }

  passthroughLayer->OnEnable();
  ApplyPassthroughVisualStyle();
  passthroughLayer->SyncToOverlay();
  passthroughLayer->LateUpdate();

  auto overlay = passthroughLayer->__cordl_internal_get_passthroughOverlay();
  if (overlay) {
    overlay->set_enabled(true);
    overlay->__cordl_internal_set_hidden(false);
    overlay->OnEnable();
  }

  LogPassthroughLayerState("after forced passthrough lifecycle", true);
}

bool EnsurePassthroughLayer() {
  if (passthroughLayer) {
    SetPassthroughVisible(true);
    return true;
  }

  if (!::GlobalNamespace::OVRManager::IsInsightPassthroughSupported()) {
    if (!passthroughUnsupportedLogged) {
      passthroughUnsupportedLogged = true;
      LogPassthroughRuntimeState("OVR insight passthrough unsupported");
    }
    return false;
  }

  SetOvrManagerPassthroughEnabled(true);

  if (::GlobalNamespace::OVRManager::HasInsightPassthroughInitFailed()) {
    if (!passthroughFailedLogged) {
      passthroughFailedLogged = true;
      LogPassthroughRuntimeState("OVR insight passthrough init failed");
    }
    return false;
  }

  if (!::GlobalNamespace::OVRManager::IsInsightPassthroughInitialized()) {
    if (!::GlobalNamespace::OVRManager::IsInsightPassthroughInitPending()) {
      bool initRequested = ::GlobalNamespace::OVRManager::InitializeInsightPassthrough();
      if (!initRequested) {
        if (!passthroughFailedLogged) {
          passthroughFailedLogged = true;
          LogPassthroughRuntimeState("OVR insight passthrough init request failed");
        }
        return false;
      }

      if (!passthroughInitRequestedLogged) {
        passthroughInitRequestedLogged = true;
        LogPassthroughRuntimeState("OVR insight passthrough init requested");
      }
    } else if (!passthroughPendingLogged) {
      passthroughPendingLogged = true;
      LogPassthroughRuntimeState("OVR insight passthrough init pending");
    }

    sceneRefreshPasses = std::max(sceneRefreshPasses, 180);
    return false;
  }

  if (!passthroughInitializedLogged) {
    passthroughInitializedLogged = true;
    LogPassthroughRuntimeState("OVR insight passthrough initialized");
  }

  auto gameObject = ::UnityEngine::GameObject::New_ctor(::StringW(kPassthroughObjectName.data()));
  if (!gameObject) {
    PaperLogger.warn("Failed to create passthrough layer GameObject.");
    return false;
  }

  gameObject->SetActive(false);
  ::UnityEngine::Object::DontDestroyOnLoad(gameObject);

  auto layer = gameObject->AddComponent<::GlobalNamespace::OVRPassthroughLayer*>();
  if (!layer) {
    PaperLogger.warn("Failed to add OVRPassthroughLayer.");
    ::UnityEngine::Object::Destroy(gameObject);
    return false;
  }

  layer->__cordl_internal_set_projectionSurfaceType(::GlobalNamespace::OVRPassthroughLayer_ProjectionSurfaceType::Reconstructed);
  layer->__cordl_internal_set_overlayType(::GlobalNamespace::OVROverlay_OverlayType::Underlay);
  layer->__cordl_internal_set_compositionDepth(-100);
  layer->__cordl_internal_set_hidden(false);
  layer->set_edgeRenderingEnabled(false);
  passthroughLayer = layer;
  ApplyPassthroughVisualStyle();

  gameObject->SetActive(true);
  LogPassthroughLayerState("after OVRPassthroughLayer SetActive", true);
  ForcePassthroughLayerLifecycleOnce();
  SetPassthroughVisible(true);
  TryCreateOverlayLayerDirectly("EnsurePassthroughLayer");
  LogPassthroughLayerState("after OVRPassthroughLayer visible", true);
  AndroidInfo("Created OVR passthrough underlay.");
  PaperLogger.info("Created OVR passthrough underlay.");
  return true;
}

void ApplyEffectIfNeeded() {
  if (gridEnvironmentName == "TutorialEnvironment" && tutorialDiagnosticBudget > 0) {
    --tutorialDiagnosticBudget;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "TUTORIAL_DIAG apply_effect inLevel=%d inMenu=%d gameplaySetting=%d menuSetting=%d policyActive=%d policyAllowed=%d effect=%d delay=%d overlay=%d",
                        inLevel, inMainMenu, gameplayPassthroughEnabled, menuPassthroughEnabled,
                        MapPolicy::IsGameplayPolicyActive(), MapPolicy::AllowsPassthrough(),
                        EffectShouldRun(), environmentCleanupDelayFrames, passthroughLayer ? 1 : 0);
  }
  if (!EffectShouldRun()) {
    SetGameplayMenuFeetVisible(false);
    return;
  }

  if (!EnsurePassthroughLayer()) {
    if (gridEnvironmentName == "TutorialEnvironment")
      __android_log_print(ANDROID_LOG_WARN, "Transparency",
                          "TUTORIAL_DIAG blocked_waiting_for_passthrough_layer");
    return;
  }

  // Transparent clearing is part of passthrough compositing, not environment
  // removal. The EnvInfo-scoped object deactivation below is the only removal path.
  MakeCameraClearsTransparent(!inLevel);
  if (inLevel) {
    SetGameplayMenuFeetVisible(true);
    // Original gameplay behavior, including Glass Desert's HUD exemption.
    if (environmentCleanupDelayFrames == 0) ApplyEnvironmentAndHudLayout();
  } else {
    // Menu-only cleanup: no gameplay environment/HUD traversal here.
    ApplyMenuDecorationsCleanup();
  }
  LogPassthroughLayerState("after applying passthrough effect");
  TryCreateOverlayLayerDirectly("ApplyEffectIfNeeded");
  SubmitOverlayLayerDirectly("ApplyEffectIfNeeded");
}

void DisableEffect(bool gameplaySceneAlreadyUnloaded = false, bool enteringLevel = false) {
  SetGameplayMenuFeetVisible(false);
  // When Campaign returns without StandardLevelGameplayManager exit hooks,
  // by the time the menu is detected the gameplay scene has already unloaded.
  // UnityW wrapper pointer checks are not sufficient to safely call SetActive
  // on objects destroyed by that unload. Discard these stale scene references.
  if (exitTraceActive) AndroidInfo("EXIT_TRACE begin overlay disable");
  SetPassthroughVisible(false);
  ResetHealthOutlineAnimation();
  if (exitTraceActive) AndroidInfo("EXIT_TRACE completed overlay disable; begin camera restore");
  RestoreGridCubeVisuals(gameplaySceneAlreadyUnloaded);
  if (gameplaySceneAlreadyUnloaded) {
    __android_log_print(ANDROID_LOG_WARN, "Transparency",
                        "EXIT_TRACE scene already unloaded: discarding %zu gameplay objects, %zu HUD transforms and %zu camera states",
                        hiddenSceneObjects.size(), modifiedHudTransforms.size(), changedCameras.size());
    hiddenSceneObjects.clear();
    modifiedHudTransforms.clear();
    changedCameras.clear();
  } else {
    RestoreCameraClears();
    if (exitTraceActive) AndroidInfo("EXIT_TRACE completed camera restore; begin scene restore");
    RestoreHiddenSceneObjects();
    if (exitTraceActive) AndroidInfo("EXIT_TRACE completed scene restore");
    RestoreHudLayout();
  }
  if (exitTraceActive) AndroidInfo("EXIT_TRACE begin menu restore");
  RestoreHiddenMenuObjects(enteringLevel);
  if (exitTraceActive) AndroidInfo("EXIT_TRACE completed menu restore; cleanup complete");
  environmentCleanupDelayFrames = 0;
  sceneRefreshPasses = 0;
  ringScanTick = 0;
}

void EnsureMenuTicker();

// The built-in tutorial doesn't use GameplayCoreInstaller, and therefore has
// no launched BeatmapKey. The Environment scene name alone isn't proof of a
// vanilla tutorial: custom maps can also select TutorialEnvironment.
// A live TutorialController is a second, tutorial-specific runtime marker.
bool HasVerifiedBuiltinTutorialController() {
  if (gridEnvironmentName != "TutorialEnvironment") return false;
  return static_cast<bool>(
      ::UnityEngine::Object::FindObjectOfType<::GlobalNamespace::TutorialController*>(true));
}

void EnterLevel(char const* source) {
  FreezeGuard::Cancel("EnterLevel");
  if (inLevel) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "LIFECYCLE EnterLevel duplicate source=%s session=%d",
                        source, gameplaySessionId);
    return;
  }
  ++gameplaySessionId;
  // Capture while the menu still exists, before disabling or unloading it.
  CacheGameplayMenuFeet();
  // The source belongs to the outgoing menu. Never dereference these scene
  // references after a level transition destroys that scene.
  menuFeetSourceTransform = nullptr;
  menuFeetOriginalParent = nullptr;
  menuFeetSourceReparented = false;
  menuFeetSearchBudget = 3;
  // Never carry a failed results panel (or its fade) into another level.
  failureResultsPending = false;
  failureResultsHoldActive = false;
  failureResultsFadeActive = false;
  tutorialCleanupLogBudget = 4;
  tutorialDiagnosticBudget = 8;
  if (gridEnvironmentName == "TutorialEnvironment")
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "TUTORIAL_DIAG enter_level source=%s gameplaySetting=%d policyActive=%d policyAllowed=%d menu=%d",
                        source, gameplayPassthroughEnabled,
                        MapPolicy::IsGameplayPolicyActive(), MapPolicy::AllowsPassthrough(), inMainMenu);
  songFinishPending = false;
  songFinishOverlayTicks = 0;
  ClearGridCubeRendererReferences("EnterLevel");
  beatLineSuppressedUpdates = 0;
  beatLineSuppressionLogBudget = 4;
  if (!MapPolicy::IsGameplayPolicyActive()) {
    // Tutorial is vanilla gameplay with no BeatmapKey. Other alternative
    // modes stay fail-closed; don't trust a stale SongCore selection or just
    // the (potentially reused) environment name.
    if (HasVerifiedBuiltinTutorialController()) {
      MapPolicy::BeginVerifiedBuiltinTutorial(gameplayPassthroughEnabled);
    } else {
      MapPolicy::BeginAlternativeGameplay(gameplayPassthroughEnabled);
      if (gridEnvironmentName == "TutorialEnvironment")
        __android_log_print(ANDROID_LOG_WARN, "Transparency",
                            "TUTORIAL_POLICY controller_not_ready; remain fail-closed");
    }
  }
  gameplayFallbackTick = 0;
  gameplayFallbackLogBudget = 24;
  pendingAlternativeGameplay = false;
  pendingAlternativeMenuAbsentSamples = 0;
  gameplaySawMenuDisappear = false;
  alternativeGameplayCleanupPasses = 0;
  alternativeGameplayCleanupAttempts = 0;
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LIFECYCLE EnterLevel begin source=%s session=%d menu=%d sceneTracked=%zu cameras=%zu",
                      source, gameplaySessionId, inMainMenu, hiddenSceneObjects.size(), changedCameras.size());
  // Restore menu decorations before gameplay, but keep MenuEnvironmentCore
  // disabled until gameplay exits to prevent menu fog leaking into levels.
  DisableEffect(false, true);
  inMainMenu = false;
  inLevel = true;
  EnsureMenuTicker();
  environmentCleanupDelayFrames = 3;
  sceneRefreshPasses = 0;
  ResetRingScanWindow();
  ringScanLogBudget = 12;
  ringScanPathLogBudget = 10;
  passthroughLayerStateLogsRemaining = 8;
  directOverlayCreateAttemptsRemaining = 24;
  overlayCreateHookLogsRemaining = 8;
  overlaySubmitHookLogsRemaining = 24;
  directOverlaySubmitFrameIndex = 0;
  directOverlaySubmitLogsRemaining = 60;
  ApplyEffectIfNeeded();
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LIFECYCLE EnterLevel complete source=%s session=%d", source, gameplaySessionId);
}

bool IsActualMenuSceneLoaded() {
  // The known active menu hierarchy is present in the Solo/Mods submenus as
  // well as the main landing view. Use it as a scene sentinel instead of
  // UnityEngine.Scene::get_isLoaded, unavailable in the Quest IL2CPP link.
  return static_cast<bool>(::UnityEngine::GameObject::Find(
      ::StringW("Wrapper/MenuEnvironmentManager")));
}

void EnsureMenuTicker() {
  if (menuTickerObject) return;
  auto gameObject = ::UnityEngine::GameObject::New_ctor(::StringW("SeeThroughMenuTicker"));
  if (!gameObject) return;
  ::UnityEngine::Object::DontDestroyOnLoad(gameObject);
  if (!gameObject->AddComponent<SeeThroughRuntime::MenuTicker*>()) {
    ::UnityEngine::Object::Destroy(gameObject);
    AndroidInfo("MENU_TICKER failed to attach Unity Update component.");
    return;
  }
  menuTickerObject = gameObject;
  AndroidInfo("MENU_TICKER created persistent menu lifecycle component.");
  // A single asynchronous .bplist download, even if the menu gets reopened.
  // Keep the whitelist policy active without the alpha.1 diagnostic UI label.
  PlaylistWhitelist::StartOnce(nullptr);
}

void ExitLevel(char const* source, bool gameplaySceneAlreadyUnloaded = false) {
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "EXIT_TRACE requested source=%s session=%d inLevel=%d",
                      source, gameplaySessionId, inLevel);
  // Deactivate only on actual teardown (OnDestroy or verified menu recovery).
  // HandleSongDidFinish no longer calls ExitLevel, so passthrough remains
  // available during the score/results transition.
  if (!inLevel) {
    AndroidInfo("EXIT_TRACE skipped duplicate exit");
    return;
  }
  if (songFinishPending) {
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - songFinishStartedAt).count();
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "LEVEL_FINISH teardown source=%s session=%d elapsedMs=%lld overlayTicks=%d sceneAlreadyUnloaded=%d",
                        source, gameplaySessionId, static_cast<long long>(elapsedMs),
                        songFinishOverlayTicks, gameplaySceneAlreadyUnloaded);
  } else {
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "LEVEL_FINISH exit_without_finish source=%s session=%d sceneAlreadyUnloaded=%d",
                        source, gameplaySessionId, gameplaySceneAlreadyUnloaded);
  }
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "EXIT_TRACE cleanup begin source=%s session=%d sceneObjects=%zu menuObjects=%zu cameras=%zu hud=%zu",
                      source, gameplaySessionId, hiddenSceneObjects.size(), hiddenMenuObjects.size(),
                      changedCameras.size(), modifiedHudTransforms.size());
  exitTraceActive = true;
  DisableEffect(gameplaySceneAlreadyUnloaded);
  exitTraceActive = false;
  inLevel = false;
  inMainMenu = false;
  songFinishPending = false;
  songFinishOverlayTicks = 0;
  gridEnvironmentActive = false;
  gridEnvironmentName.clear();
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "BEAT_LINE gameplay exit session=%d characteristic=%d suppressedUpdates=%d",
                      gameplaySessionId, rotationalCharacteristic, beatLineSuppressedUpdates);
  rotationalBeatmapActive = false;
  rotationalCharacteristic = -1;
  MapPolicy::EndGameplay();
  pendingAlternativeGameplay = false;
  pendingAlternativeMenuAbsentSamples = 0;
  gameplaySawMenuDisappear = false;
  alternativeGameplayCleanupPasses = 0;
  alternativeGameplayCleanupAttempts = 0;
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "EXIT_TRACE cleanup complete source=%s session=%d", source, gameplaySessionId);
}

void EnterMenu() {
  FreezeGuard::Cancel("EnterMenu");
  if (inLevel) return;
  EnsureMenuTicker();
  CacheGameplayMenuFeet();
  SetGameplayMenuFeetVisible(false);
  const bool enteringMenuScene = !inMainMenu;
  // Only restore a core deferred for the gameplay transition when we
  // actually enter the menu; UI navigation must not toggle scenery.
  if (enteringMenuScene && !hiddenMenuObjects.empty()) RestoreHiddenMenuObjects();
  inMainMenu = true;
  if (enteringMenuScene) {
    menuOverlayRetryCycles = 0;
    menuOverlayRetryFrames = 0;
    directOverlayCreateAttemptsRemaining = 24;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "MENU_SCENE entered, passthroughEnabled=%d", menuPassthroughEnabled);
  }
  if (EffectShouldRun()) ApplyEffectIfNeeded();
}

// Recovery shared by menu ticker and settings callbacks. Campaign (or other
// nonstandard modes) can return to the menu without StandardLevelGameplayManager
// calling OnDestroy/HandleSongDidFinish, leaving inLevel=true incorrectly.
bool RecoverStaleGameplayMenu(char const* source) {
  if (!inLevel || !IsActualMenuSceneLoaded()) return false;
  auto standardManager =
      ::UnityEngine::Object::FindObjectOfType<::GlobalNamespace::StandardLevelGameplayManager*>(true);
  if (standardManager) return false; // Normal Solo exit hooks own this path.
  __android_log_print(ANDROID_LOG_WARN, "Transparency",
                      "LIFECYCLE recovering stale gameplay state source=%s session=%d menuSeenAbsent=%d",
                      source, gameplaySessionId, gameplaySawMenuDisappear);
  ExitLevel(source, true); // Scene was already unloaded at menu recovery.
  EnterMenu();
  return true;
}

void RefreshSettingEffect() {
  if (EffectShouldRun()) {
    sceneRefreshPasses = 0;
    ApplyEffectIfNeeded();
  } else {
    DisableEffect();
  }
}

void RegisterGameplaySetupToggle() {
  if (bsmlRegistered) {
    return;
  }

  try {
    BSML::Init();
    bsmlRegistered = BSML::Register::RegisterGameplaySetupTab(
        "SeeThrough",
        [](UnityEngine::GameObject* parent, bool firstActivation) {
          if (!parent || !firstActivation) {
            return;
          }

          auto container = BSML::Lite::CreateScrollableSettingsContainer(parent->get_transform());
          auto settingsParent = container ? container->get_transform() : parent->get_transform();
          // Retain the existing Mods tab and rebuild its contents with a clean
          // separation between passthrough policy and camera customization.

          auto gameplayToggle = BSML::Lite::CreateToggle(
              settingsParent, "Gameplay Passthrough", gameplayPassthroughEnabled, [](bool value) {
                RecoverStaleGameplayMenu("GameplayToggleRecovery");
                gameplayPassthroughEnabled = value;
                WriteGameplayEnabledConfig(value);
                if (inLevel) RefreshSettingEffect();
              });
          if (gameplayToggle) gameplayToggle->get_gameObject()->set_name("SeeThroughGameplayToggle");

          auto menuToggle = BSML::Lite::CreateToggle(
              settingsParent, "Main Menu Passthrough", menuPassthroughEnabled, [](bool value) {
                RecoverStaleGameplayMenu("MenuToggleRecovery");
                menuPassthroughEnabled = value;
                WriteMenuEnabledConfig(value);
                if (!inLevel) {
                  EnsureMenuTicker();
                  if (value) {
                    menuHierarchyDumped = false;
                    menuOverlayRetryFrames = 0;
                    menuOverlayRetryCycles = 0;
                    directOverlayCreateAttemptsRemaining = 24;
                    if (IsActualMenuSceneLoaded()) EnterMenu();
                  } else {
                    RefreshSettingEffect();
                  }
                }
              });
          if (menuToggle) menuToggle->get_gameObject()->set_name("SeeThroughMenuToggle");

          // Gameplay policy belongs next to the gameplay/menu toggles rather
          // than in the standalone appearance customization panel.
          auto mapOverrideToggle = BSML::Lite::CreateToggle(
              settingsParent, "Allow Passthrough on Modded Maps",
              getModConfig().AllowProtectedMaps.GetValue(), [](bool value) {
                getModConfig().AllowProtectedMaps.SetValue(value);
                MapPolicy::SetOverride(value);
              });
          if (mapOverrideToggle) {
            mapOverrideToggle->get_gameObject()->set_name("SeeThroughModdedMapOverrideToggle");
            BSML::Lite::AddHoverHint(mapOverrideToggle->get_transform(),
                "Allow passthrough on maps that need visual mods. Scores are disabled on required-mod maps; Chroma suggestions keep scores enabled.");
          }


        },
        BSML::MenuType::All);
  } catch (...) {
    AndroidInfo("BSML gameplay setup toggle registration threw an exception.");
    PaperLogger.warn("BSML gameplay setup toggle registration threw an exception.");
    return;
  }

  if (bsmlRegistered) {
    PaperLogger.info("Registered gameplay setup toggle.");
  } else {
    PaperLogger.warn("Failed to register gameplay setup toggle.");
  }
}
void BuildCustomizationPanel(::UnityEngine::Transform* viewRoot) {
  if (!viewRoot) return;
  auto container = BSML::Lite::CreateScrollableSettingsContainer(viewRoot);
  ::UnityEngine::Transform* settingsParent = container
      ? static_cast<::UnityEngine::Transform*>(container->get_transform()) : viewRoot;
  // Existing customization settings, moved out of the Solo Mods tab.
          // Quest BSML's ScrollViewContentContainer has childControlHeight=false.
          // LayoutElement preferredHeight ALONE is ignored there: the scroll
          // group's child height is taken from RectTransform.sizeDelta.y.
          // Set both explicitly so the gaps are visible on the headset.
          auto addSpacer = [settingsParent](float height) {
            auto blank = BSML::Lite::CreateText(settingsParent, " ");
            if (!blank) return;
            blank->set_fontSize(1.0f);
            auto rect = blank->get_rectTransform();
            if (rect) rect->set_sizeDelta({0.0f, height});
            auto go = blank->get_gameObject();
            auto layout = go->GetComponent<::UnityEngine::UI::LayoutElement*>();
            if (!layout) layout = go->AddComponent<::UnityEngine::UI::LayoutElement*>();
            if (layout) {
              layout->set_minHeight(height);
              layout->set_preferredHeight(height);
              layout->set_flexibleHeight(0.0f);
            }
          };
          addSpacer(9.0f);

          auto outlineToggle = BSML::Lite::CreateToggle(
              settingsParent, "Outline Effect", outlineEffectEnabled, [](bool enabled) {
                if (enabled && outlineHealthFlashEnabled) return;
                outlineEffectEnabled = enabled;
                getModConfig().OutlineEffect.SetValue(enabled);
                RefreshOutlineModeControls();
                if (EffectShouldRun() && passthroughLayer) {
                  ApplyPassthroughVisualStyle();
                  passthroughLayer->SyncToOverlay();
                }
              });
          if (outlineToggle) {
            auto toggleObject = outlineToggle->get_gameObject();
            toggleObject->set_name("SeeThroughOutlineEffectToggle");
            outlineToggleGroup = toggleObject->GetComponent<::UnityEngine::CanvasGroup*>();
            if (!outlineToggleGroup)
              outlineToggleGroup = toggleObject->AddComponent<::UnityEngine::CanvasGroup*>();
            BSML::Lite::AddHoverHint(outlineToggle->get_transform(),
                "Use custom RGB outlines. Mutually exclusive with health-reactive outlines.");
          }
          // Independent edge color controls; no interaction with the existing
          // RGB/HSL/HSV feed tint or brightness/contrast slider values.
          const auto refreshOutlineColor = []() {
            if (EffectShouldRun() && passthroughLayer) {
              ApplyPassthroughVisualStyle();
              passthroughLayer->SyncToOverlay();
            }
          };
          auto outlineRedSlider = BSML::Lite::CreateSliderSetting(
              settingsParent, "Outline Red", 0.01f, outlineRed, 0.0f, 1.0f,
              0.05f, true, {0, 0}, [refreshOutlineColor](float value) {
                outlineRed = std::clamp(value, 0.0f, 1.0f);
                getModConfig().OutlineRed.SetValue(outlineRed);
                refreshOutlineColor();
              });
          if (outlineRedSlider) outlineColorRows[0] = outlineRedSlider->get_gameObject();
          auto outlineGreenSlider = BSML::Lite::CreateSliderSetting(
              settingsParent, "Outline Green", 0.01f, outlineGreen, 0.0f, 1.0f,
              0.05f, true, {0, 0}, [refreshOutlineColor](float value) {
                outlineGreen = std::clamp(value, 0.0f, 1.0f);
                getModConfig().OutlineGreen.SetValue(outlineGreen);
                refreshOutlineColor();
              });
          if (outlineGreenSlider) outlineColorRows[1] = outlineGreenSlider->get_gameObject();
          auto outlineBlueSlider = BSML::Lite::CreateSliderSetting(
              settingsParent, "Outline Blue", 0.01f, outlineBlue, 0.0f, 1.0f,
              0.05f, true, {0, 0}, [refreshOutlineColor](float value) {
                outlineBlue = std::clamp(value, 0.0f, 1.0f);
                getModConfig().OutlineBlue.SetValue(outlineBlue);
                refreshOutlineColor();
              });
          if (outlineBlueSlider) outlineColorRows[2] = outlineBlueSlider->get_gameObject();
          RefreshOutlineRows();
          addSpacer(6.0f);

          // Keep both mode toggles visible, but grey out the unavailable one.
          // These controls are exclusive; health red never adds to static RGB.
          auto healthFlashToggle = BSML::Lite::CreateToggle(
              settingsParent, "Outline flash on health loss",
              outlineHealthFlashEnabled, [](bool enabled) {
                if (enabled && outlineEffectEnabled) return;
                outlineHealthFlashEnabled = enabled;
                getModConfig().OutlineHealthFlash.SetValue(enabled);
                ResetHealthOutlineAnimation();
                RefreshOutlineModeControls();
                if (EffectShouldRun() && passthroughLayer) {
                  ApplyPassthroughVisualStyle();
                  passthroughLayer->SyncToOverlay();
                }
              });
          if (healthFlashToggle) {
            auto toggleObject = healthFlashToggle->get_gameObject();
            toggleObject->set_name("SeeThroughOutlineHealthFlashToggle");
            outlineHealthToggleGroup = toggleObject->GetComponent<::UnityEngine::CanvasGroup*>();
            if (!outlineHealthToggleGroup)
              outlineHealthToggleGroup = toggleObject->AddComponent<::UnityEngine::CanvasGroup*>();
            BSML::Lite::AddHoverHint(healthFlashToggle->get_transform(),
                "Flash red on health loss and pulse red when health is low. "
                "Mutually exclusive with custom RGB outlines.");
          }
          RefreshOutlineModeControls();
          addSpacer(6.0f);

          // Mode-specific groups are toggled, not regenerated. Each mode retains
          // its saved adjustments when the dropdown switches color spaces.
          static std::array<std::string_view, 3> modes = {"RGB", "HSL", "HSV"};
          auto modeIndex = std::clamp(static_cast<int>(colorSettings.mode), 0, 2);
          auto modeDropdown = BSML::Lite::CreateDropdown(
              settingsParent, "Color Mode", modes[modeIndex],
              std::span<std::string_view>(modes), [](StringW selected) {
                const std::string name = static_cast<std::string>(selected);
                if (name == "RGB") colorSettings.mode = SeeThroughColor::Mode::RGB;
                else if (name == "HSL") colorSettings.mode = SeeThroughColor::Mode::HSL;
                else if (name == "HSV") colorSettings.mode = SeeThroughColor::Mode::HSV;
                getModConfig().ColorMode.SetValue(static_cast<int>(colorSettings.mode));
                RefreshModeGroups();
                SeeThroughColor::SetSettings(colorSettings);
                if (EffectShouldRun()) ApplyPassthroughVisualStyle();
              });
          if (modeDropdown) BSML::Lite::AddHoverHint(modeDropdown->get_transform(),
              "Choose one color mode. Each mode saves its own settings.");

          auto changeColor = []() {
            SeeThroughColor::SetSettings(colorSettings);
            if (EffectShouldRun()) ApplyPassthroughVisualStyle();
          };

          // Direct-child slider rows are measured by BSML's scroll layout.
          // Only one color space is shown at once, without nested height
          // calculations that previously caused labels/controls to overlap.
          auto redSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Red", 0.01f, colorSettings.rgbRed, 0.0f, 2.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.rgbRed = std::clamp(v, 0.0f, 2.0f);
              getModConfig().RgbRed.SetValue(colorSettings.rgbRed);
              changeColor();
            });
          if (redSlider) rgbModeRows[0] = redSlider->get_gameObject();

          auto greenSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Green", 0.01f, colorSettings.rgbGreen, 0.0f, 2.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.rgbGreen = std::clamp(v, 0.0f, 2.0f);
              getModConfig().RgbGreen.SetValue(colorSettings.rgbGreen);
              changeColor();
            });
          if (greenSlider) rgbModeRows[1] = greenSlider->get_gameObject();

          auto blueSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Blue", 0.01f, colorSettings.rgbBlue, 0.0f, 2.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.rgbBlue = std::clamp(v, 0.0f, 2.0f);
              getModConfig().RgbBlue.SetValue(colorSettings.rgbBlue);
              changeColor();
            });
          if (blueSlider) rgbModeRows[2] = blueSlider->get_gameObject();

          auto hslHueSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Hue", 1.0f, colorSettings.hslHue, -180.0f, 180.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.hslHue = std::clamp(v, -180.0f, 180.0f);
              getModConfig().HslHue.SetValue(colorSettings.hslHue);
              changeColor();
            });
          if (hslHueSlider) hslModeRows[0] = hslHueSlider->get_gameObject();

          auto hslSaturationSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Saturation", 0.01f, colorSettings.hslSaturation, 0.0f, 2.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.hslSaturation = std::clamp(v, 0.0f, 2.0f);
              getModConfig().HslSaturation.SetValue(colorSettings.hslSaturation);
              changeColor();
            });
          if (hslSaturationSlider) hslModeRows[1] = hslSaturationSlider->get_gameObject();

          auto hslLightnessSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Lightness", 0.01f, colorSettings.hslLightness, -1.0f, 1.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.hslLightness = std::clamp(v, -1.0f, 1.0f);
              getModConfig().HslLightness.SetValue(colorSettings.hslLightness);
              changeColor();
            });
          if (hslLightnessSlider) hslModeRows[2] = hslLightnessSlider->get_gameObject();

          auto hsvHueSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Hue", 1.0f, colorSettings.hsvHue, -180.0f, 180.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.hsvHue = std::clamp(v, -180.0f, 180.0f);
              getModConfig().HsvHue.SetValue(colorSettings.hsvHue);
              changeColor();
            });
          if (hsvHueSlider) hsvModeRows[0] = hsvHueSlider->get_gameObject();

          auto hsvSaturationSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Saturation", 0.01f, colorSettings.hsvSaturation, 0.0f, 2.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.hsvSaturation = std::clamp(v, 0.0f, 2.0f);
              getModConfig().HsvSaturation.SetValue(colorSettings.hsvSaturation);
              changeColor();
            });
          if (hsvSaturationSlider) hsvModeRows[1] = hsvSaturationSlider->get_gameObject();

          auto hsvValueSlider = BSML::Lite::CreateSliderSetting(settingsParent, "Value", 0.01f, colorSettings.hsvValue, 0.0f, 2.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
              colorSettings.hsvValue = std::clamp(v, 0.0f, 2.0f);
              getModConfig().HsvValue.SetValue(colorSettings.hsvValue);
              changeColor();
            });
          if (hsvValueSlider) hsvModeRows[2] = hsvValueSlider->get_gameObject();

          RefreshModeGroups();

          BSML::Lite::CreateSliderSetting(settingsParent, "Brightness", 0.01f,
              colorSettings.brightness, -1.0f, 1.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
                colorSettings.brightness = std::clamp(v, -1.0f, 1.0f);
                WriteFloatConfig(kBrightnessConfigKey, colorSettings.brightness);
                changeColor();
              });
          BSML::Lite::CreateSliderSetting(settingsParent, "Contrast", 0.01f,
              colorSettings.contrast, -1.0f, 1.0f, 0.05f, true, {0, 0}, [changeColor](float v) {
                colorSettings.contrast = std::clamp(v, -1.0f, 1.0f);
                WriteFloatConfig(kContrastConfigKey, colorSettings.contrast);
                changeColor();
              });

}

} // namespace

void SeeThroughRuntime::CustomizationViewController::DidActivate(
    bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
  if (!firstActivation) return;
  BuildCustomizationPanel(this->get_transform());
}

void SeeThroughRuntime::CustomizationFlowCoordinator::Awake() {
  if (!customizationView) {
    customizationView = BSML::Helpers::CreateViewController<
        SeeThroughRuntime::CustomizationViewController*>();
  }
}

void SeeThroughRuntime::CustomizationFlowCoordinator::DidActivate(
    bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
  if (!firstActivation) return;
  SetTitle("SeeThrough Customization", HMUI::ViewController::AnimationType::In);
  this->____showBackButton = true;
  ProvideInitialViewControllers(customizationView, nullptr, nullptr, nullptr, nullptr);
}

void SeeThroughRuntime::CustomizationFlowCoordinator::BackButtonWasPressed(
    HMUI::ViewController* topViewController) {
  if (this->____parentFlowCoordinator) {
    this->____parentFlowCoordinator->DismissFlowCoordinator(
        this, HMUI::ViewController::AnimationDirection::Horizontal, nullptr, false);
  }
}

void SeeThroughRuntime::MenuTicker::Update() {
  FreezeGuard::Pulse();
  // Continue the post-failure fade after the ResultsViewController disappears.
  // If menu passthrough is normally OFF, keep the underlay until the 0.4s
  // fade finishes, then restore the previous opaque menu/camera state.
  if (failureResultsFadeActive && !inLevel && passthroughLayer) {
    if (ApplyPassthroughVisualStyle())
      passthroughLayer->SyncToOverlay();
    if (!failureResultsFadeActive && !menuPassthroughEnabled) {
      DisableEffect();
      return;
    }
  }
  // Animate only while active: no hierarchy scans, and no overlay sync when
  // the red style hasn't changed. Works even for alternative game managers.
  if ((outlineDamageFlashActive || outlineCriticalPulseActive ||
       outlineRecoveryFadeActive || outlineDeathRampActive) &&
      outlineHealthFlashEnabled && inLevel && EffectShouldRun() && passthroughLayer) {
    if (ApplyPassthroughVisualStyle())
      passthroughLayer->SyncToOverlay();
  }
  if (!boundarySuppressionDesired && !boundarySuppressionConfirmed) {
    RequestBoundarySuppression(false, "TickerRestoreRetry");
  }
  // Ensure a missing/disabled overlay or policy change releases the boundary
  // even when a gameplay manager stops calling its normal Update callback.
  if (boundarySuppressionDesired &&
      (!EffectShouldRun() || !passthroughLayer ||
       !passthroughLayer->get_enabled() ||
       !passthroughLayer->get_gameObject() ||
       !passthroughLayer->get_gameObject()->get_activeInHierarchy() ||
       passthroughLayer->__cordl_internal_get_hidden())) {
    RequestBoundarySuppression(false, "TickerFailsafe");
  }
  if (inLevel) {
    // Inspect scene presence independently of enabled options. An alternative
    // gameplay manager may not invoke StandardLevelGameplayManager::OnDestroy.
    ++gameplayFallbackTick;
    if ((gameplayFallbackTick % 12) == 0) {
      const bool menuLoaded = IsActualMenuSceneLoaded();
      if (!menuLoaded) gameplaySawMenuDisappear = true;
      if (menuLoaded && gameplaySawMenuDisappear) {
        // The menu hierarchy reappeared after gameplay. Recover even if its
        // MainMenuViewController did not activate (e.g. Campaign menus).
        if (RecoverStaleGameplayMenu("MenuHierarchyReturned")) return;
      }
    }
    // The standard gameplay manager can stop Update() once the song finishes,
    // before OnDestroy. Maintain the compositor layer during this short
    // transition without redoing expensive environment cleanup.
    if (songFinishPending && EffectShouldRun() && passthroughLayer) {
      SubmitOverlayLayerDirectly("LevelFinishTicker");
      ++songFinishOverlayTicks;
      if (songFinishOverlayTicks == 1 || songFinishOverlayTicks == 120)
        __android_log_print(ANDROID_LOG_INFO, "Transparency",
                            "LEVEL_FINISH overlay heartbeat session=%d ticks=%d",
                            gameplaySessionId, songFinishOverlayTicks);
    }
    // Alternative gameplay managers may lack StandardLevelGameplayManager
    // updates. Maintain the underlay in a bounded fallback, not every frame.
    if (gameplayFallbackTick % 30 != 0) return;
    const bool hasStandardManager = static_cast<bool>(
        ::UnityEngine::Object::FindObjectOfType<::GlobalNamespace::StandardLevelGameplayManager*>(true));
    if (gameplayFallbackLogBudget > 0) {
      --gameplayFallbackLogBudget;
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "LIFECYCLE gameplay ticker session=%d standardManager=%d menuScene=%d overlay=%d refresh=%d",
                          gameplaySessionId, hasStandardManager, IsActualMenuSceneLoaded(),
                          passthroughLayer ? 1 : 0, sceneRefreshPasses);
    }
    if (!hasStandardManager && gameplayPassthroughEnabled) {
      // The TutorialController may be instantiated after the menu departed.
      // If the initial unknown-metadata policy blocked the tutorial, retry
      // its narrow verification before spending the single cleanup pass.
      if (gridEnvironmentName == "TutorialEnvironment" &&
          !MapPolicy::AllowsPassthrough() &&
          HasVerifiedBuiltinTutorialController()) {
        if (MapPolicy::BeginVerifiedBuiltinTutorial(gameplayPassthroughEnabled)) {
          alternativeGameplayCleanupPasses = 0;
          alternativeGameplayCleanupAttempts = 0;
          __android_log_print(ANDROID_LOG_INFO, "Transparency",
                              "TUTORIAL_POLICY late_verified session=%d tick=%d",
                              gameplaySessionId, gameplayFallbackTick);
        }
      }
      // A verified tutorial may have just changed the policy. Do not create
      // or submit passthrough on any other disallowed alternative map.
      if (!EffectShouldRun()) return;
      // Calling ApplyEffectIfNeeded here every 30 frames repeatedly scans all
      // Transforms and ring components, causing severe Campaign stutters.
      // Keep XR submission independent; run one delayed full cleanup per
      // environment load/restart. Later ticks only submit the OVR layer and
      // periodically check TrackLaneRing components.
      if (!passthroughLayer) EnsurePassthroughLayer();
      if ((gameplayFallbackTick % 90) == 30 &&
          alternativeGameplayCleanupPasses < kMaxAlternativeGameplayCleanupPasses &&
          alternativeGameplayCleanupAttempts < 12) {
        ++alternativeGameplayCleanupAttempts;
        if (passthroughLayer) {
          if (environmentCleanupDelayFrames > 0) environmentCleanupDelayFrames = 0;
          ApplyEffectIfNeeded();
          ++alternativeGameplayCleanupPasses;
          __android_log_print(ANDROID_LOG_INFO, "Transparency",
                              "LIFECYCLE alternate cleanup pass=%d tick=%d",
                              alternativeGameplayCleanupPasses, gameplayFallbackTick);
        }
      }
      // Check for dynamically spawned TrackLaneRing objects less frequently
      // than the original Campaign fallback; no full environment traversal.
      if (RingScanWindowOpen() && gameplayFallbackTick % 120 == 0)
        HideGameplayTrackLaneRings();
      SubmitOverlayLayerDirectly("GameplayTickerFallback");
    }
    return;
  }

  // Track the menu scene even if menu passthrough was turned off: it is also
  // needed to identify nonstandard gameplay starts and restore state.
  if (++menuTickerFrames % 12 == 0) {
    const bool menuLoaded = IsActualMenuSceneLoaded();
    if (menuLoaded && !menuFeetSourceTransform) CacheGameplayMenuFeet();
    if (menuLoaded != menuSceneLoadedLastReported) {
      menuSceneLoadedLastReported = menuLoaded;
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "MENU_TICKER sceneLoaded=%d inMainMenu=%d pendingAlternative=%d",
                          menuLoaded, inMainMenu, pendingAlternativeGameplay);
    }

    if (pendingAlternativeGameplay && !menuLoaded) {
      if (++pendingAlternativeMenuAbsentSamples >= 2) {
        __android_log_print(ANDROID_LOG_INFO, "Transparency",
                            "LIFECYCLE alternate gameplay menu departed; start fallback");
        EnterLevel("MenuDepartureAfterEnvironmentSetup");
        return;
      }
    } else if (menuLoaded) {
      pendingAlternativeMenuAbsentSamples = 0;
    }

    if (menuLoaded && !inMainMenu) EnterMenu();
    else if (!menuLoaded && inMainMenu &&
             !failureResultsHoldActive && !failureResultsFadeActive) {
      DisableEffect();
      inMainMenu = false;
    }
  }

  if (!EffectShouldRun() || !passthroughLayer) return;
  auto overlay = GetPassthroughOverlay();
  if (overlay && overlay->get_layerId() != 0) {
    SubmitOverlayLayerDirectly("MenuTicker");
  } else if (++menuOverlayRetryFrames % 12 == 0) {
    if (directOverlayCreateAttemptsRemaining <= 0) {
      if (menuOverlayRetryCycles >= 3) return;
      ++menuOverlayRetryCycles;
      directOverlayCreateAttemptsRemaining = 24;
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "MENU_TICKER overlay retry window=%d", menuOverlayRetryCycles);
    }
    TryCreateOverlayLayerDirectly("MenuTicker");
  }
}

MAKE_HOOK_MATCH(OVROverlay_CreateLayer, &::GlobalNamespace::OVROverlay::CreateLayer, bool, ::GlobalNamespace::OVROverlay* self, int32_t mipLevels, int32_t sampleCount,
                ::GlobalNamespace::OVRPlugin_EyeTextureFormat etFormat, int32_t flags, ::GlobalNamespace::OVRPlugin_Sizei size, ::GlobalNamespace::OVRPlugin_OverlayShape shape) {
  int32_t beforeLayerId = self ? self->get_layerId() : -1;
  bool result = OVROverlay_CreateLayer(self, mipLevels, sampleCount, etFormat, flags, size, shape);

  if (IsTransparencyOverlay(self) && overlayCreateHookLogsRemaining > 0) {
    overlayCreateHookLogsRemaining--;
    int32_t afterLayerId = self ? self->get_layerId() : -1;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "OVROverlay CreateLayer result=%d beforeId=%d afterId=%d mip=%d samples=%d format=%d flags=%d size=%dx%d shape=%d", result, beforeLayerId, afterLayerId,
                        mipLevels, sampleCount, static_cast<int32_t>(etFormat), flags, size.w, size.h, static_cast<int32_t>(shape));
    PaperLogger.info("OVROverlay CreateLayer result={}, beforeId={}, afterId={}, mip={}, samples={}, format={}, flags={}, size={}x{}, shape={}", result, beforeLayerId, afterLayerId,
                     mipLevels, sampleCount, static_cast<int32_t>(etFormat), flags, size.w, size.h, static_cast<int32_t>(shape));
  }

  return result;
}

MAKE_HOOK_MATCH(OVROverlay_SubmitLayer, &::GlobalNamespace::OVROverlay::SubmitLayer, bool, ::GlobalNamespace::OVROverlay* self, bool overlay, bool headLocked,
                bool noDepthBufferTesting, ::GlobalNamespace::OVRPose pose, ::UnityEngine::Vector3 scale, int32_t frameIndex) {
  bool result = OVROverlay_SubmitLayer(self, overlay, headLocked, noDepthBufferTesting, pose, scale, frameIndex);

  if (IsTransparencyOverlay(self) && overlaySubmitHookLogsRemaining > 0) {
    overlaySubmitHookLogsRemaining--;
    int32_t layerId = self ? self->get_layerId() : -1;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "OVROverlay SubmitLayer result=%d layerId=%d overlay=%d headLocked=%d noDepth=%d frame=%d scale=%.3f,%.3f,%.3f",
                        result, layerId, overlay, headLocked, noDepthBufferTesting, frameIndex, scale.x, scale.y, scale.z);
    PaperLogger.info("OVROverlay SubmitLayer result={}, layerId={}, overlay={}, headLocked={}, noDepth={}, frame={}, scale={},{},{}", result, layerId, overlay, headLocked,
                     noDepthBufferTesting, frameIndex, scale.x, scale.y, scale.z);
  }

  return result;
}

// Use actual menu activation; do not assume a scene name or rely on unknown
// menu environment object hierarchies from EnvInfo.
// This is the real Beat Saber post-level results panel; regular cleared
// results and auto-retry transitions must not inherit a failed red outline.
MAKE_HOOK_MATCH(ResultsViewController_DidActivate,
                &::GlobalNamespace::ResultsViewController::DidActivate, void,
                ::GlobalNamespace::ResultsViewController* self,
                bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
  ResultsViewController_DidActivate(self, firstActivation, addedToHierarchy,
                                    screenSystemEnabling);
  auto* results = self ? self->__cordl_internal_get__levelCompletionResults() : nullptr;
  const int endState = results ?
      static_cast<int>(results->__cordl_internal_get_levelEndStateType().value__) : -1;
  const bool validFailedResults = endState == 2; // LevelEndStateType::Failed
  if (!failureResultsPending || !validFailedResults ||
      !outlineHealthFlashEnabled || inLevel) {
    if (results && endState != 2) failureResultsPending = false;
    return;
  }
  failureResultsPending = false;
  failureResultsHoldActive = true;
  failureResultsFadeActive = false;
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
      "OUTLINE_RESULTS failed panel active; holding full red");
  // The menu setting can be OFF. Enable SeeThrough just for the failed
  // results view, respecting the player's original setting on departure.
  EnterMenu();
  if (EffectShouldRun()) {
    ApplyEffectIfNeeded();
    if (passthroughLayer && ApplyPassthroughVisualStyle())
      passthroughLayer->SyncToOverlay();
  }
}

MAKE_HOOK_MATCH(ResultsViewController_DidDeactivate,
                &::GlobalNamespace::ResultsViewController::DidDeactivate, void,
                ::GlobalNamespace::ResultsViewController* self,
                bool removedFromHierarchy, bool screenSystemDisabling) {
  if (failureResultsHoldActive) {
    failureResultsHoldActive = false;
    failureResultsFadeActive = true;
    failureResultsFadeStartedAt = std::chrono::steady_clock::now();
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
        "OUTLINE_RESULTS panel closed; fading full red to zero in %.2fs",
        kFailureResultsFadeSeconds);
  }
  ResultsViewController_DidDeactivate(self, removedFromHierarchy,
                                      screenSystemDisabling);
}

MAKE_HOOK_MATCH(MainMenuViewController_DidActivate, &::GlobalNamespace::MainMenuViewController::DidActivate, void,
                ::GlobalNamespace::MainMenuViewController* self, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
  MainMenuViewController_DidActivate(self, firstActivation, addedToHierarchy, screenSystemEnabling);
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LIFECYCLE MainMenu DidActivate inLevel=%d session=%d", inLevel, gameplaySessionId);
  if (inLevel) ExitLevel("MainMenuActivationFallback", true);
  EnterMenu();
}

MAKE_HOOK_MATCH(GameplayCoreInstaller_InstallBindings, &::GlobalNamespace::GameplayCoreInstaller::InstallBindings, void, ::GlobalNamespace::GameplayCoreInstaller* self) {
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LIFECYCLE GameplayCoreInstaller begin inLevel=%d", inLevel);
  GameplayCoreInstaller_InstallBindings(self);
  AndroidInfo("LIFECYCLE GameplayCoreInstaller original complete");
  // Compare the *launched* beatmapKey against SongCore's selected difficulty.
  // If the metadata is stale or missing for a custom level, fail closed.
  auto sceneData = self->_sceneSetupData;
  // Exact Beat Saber 1.45.3 characteristic values: 4 = 360Degree,
  // 5 = 90Degree. Other characteristics (including Standard) are untouched.
  rotationalBeatmapActive = false;
  rotationalCharacteristic = -1;
  if (sceneData && sceneData->beatmapLevel) {
    rotationalCharacteristic = static_cast<int>(sceneData->beatmapKey.characteristic);
    rotationalBeatmapActive =
        sceneData->beatmapKey.characteristic == ::GlobalNamespace::BeatmapCharacteristic::Degree90 ||
        sceneData->beatmapKey.characteristic == ::GlobalNamespace::BeatmapCharacteristic::Degree360;
    const bool isCustom = static_cast<bool>(
        i2c::try_cast<SongCore::SongLoader::CustomBeatmapLevel*>(sceneData->beatmapLevel));
    MapPolicy::BeginGameplay(sceneData->beatmapKey, isCustom, gameplayPassthroughEnabled);
  } else {
    MapPolicy::BeginAlternativeGameplay(gameplayPassthroughEnabled);
  }
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "BEAT_LINE launched characteristic=%d rotational=%d passthroughAllowed=%d",
                      rotationalCharacteristic, rotationalBeatmapActive,
                      gameplayPassthroughEnabled && MapPolicy::AllowsPassthrough());
  EnterLevel("GameplayCoreInstaller");
}

MAKE_HOOK_MATCH(EnvironmentSceneSetup_InstallBindings, &::GlobalNamespace::EnvironmentSceneSetup::InstallBindings, void, ::GlobalNamespace::EnvironmentSceneSetup* self) {
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LIFECYCLE EnvironmentSceneSetup begin inLevel=%d inMenu=%d",
                      inLevel, inMainMenu);
  // Data is supplied by the game's actual EnvironmentSceneSetup installer.
  // This gates visual changes to GridEnvironment, not arbitrary "Cube" names.
  auto sceneSetup = self->_sceneSetupData;
  gridEnvironmentName = sceneSetup ? ToStdString(sceneSetup->environmentSerializedName) : "";
  gridEnvironmentActive = gridEnvironmentName == "GridEnvironment";
  if (gridEnvironmentName == "TutorialEnvironment") tutorialDiagnosticBudget = 8;
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "GRID_ENV detected scene=%s grid=%d inLevel=%d",
                      gridEnvironmentName.c_str(), gridEnvironmentActive, inLevel);
  if (gridEnvironmentName == "TutorialEnvironment")
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "TUTORIAL_DIAG scene_setup inLevel=%d inMenu=%d gameplaySetting=%d policyActive=%d policyAllowed=%d",
                        inLevel, inMainMenu, gameplayPassthroughEnabled,
                        MapPolicy::IsGameplayPolicyActive(), MapPolicy::AllowsPassthrough());
  EnvironmentSceneSetup_InstallBindings(self);
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LIFECYCLE EnvironmentSceneSetup original complete inLevel=%d",
                      inLevel);
  // Environment setup can finish before the old menu is unloaded. If the
  // normal GameplayCoreInstaller fires it wins and clears the pending flag;
  // otherwise the persistent ticker starts the alternative mode only after
  // the menu hierarchy genuinely disappears.
  if (!inLevel) {
    if (!IsActualMenuSceneLoaded()) {
      EnterLevel("EnvironmentSceneSetupFallback");
    } else {
      pendingAlternativeGameplay = true;
      pendingAlternativeMenuAbsentSamples = 0;
      AndroidInfo("LIFECYCLE alternate gameplay pending menu departure");
    }
  }
  if (inLevel) {
    // Campaign Restart recreates EnvironmentSceneSetup while inLevel remains
    // true. A previous 3-pass fallback budget may be exhausted, leaving the
    // newly instantiated scenery visible. New environment objects invalidate
    // references from the old environment; never dereference them here.
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "LIFECYCLE environment setup in session=%d: refresh cleanup; oldSceneObjects=%zu oldHud=%zu oldCameras=%zu",
                        gameplaySessionId, hiddenSceneObjects.size(),
                        modifiedHudTransforms.size(), changedCameras.size());
    hiddenSceneObjects.clear();
    modifiedHudTransforms.clear();
    changedCameras.clear();
    ClearGridCubeRendererReferences("EnvironmentSceneSetup replaced scene");
    alternativeGameplayCleanupPasses = 0;
    alternativeGameplayCleanupAttempts = 0;
    gameplayFallbackTick = 0;
    ResetRingScanWindow();
    environmentCleanupDelayFrames = 3;
    sceneRefreshPasses = 0;
    ApplyEffectIfNeeded();
  }
}

// Grid laser colors are updated by light events (not Renderer.enabled).
// Intercept only the six EnvInfo cube sets, preserving the event callback and
// underlying TubeBloomPrePassLightWithId controller lifecycle.
MAKE_HOOK_MATCH(GridCube_ColorWasSet, &::GlobalNamespace::TubeBloomPrePassLightWithId::ColorWasSet,
                void, ::GlobalNamespace::TubeBloomPrePassLightWithId* self, ::UnityEngine::Color color) {
  if (self && inLevel && gridEnvironmentActive && EffectShouldRun() &&
      GridCubeGroupSide(self->get_transform()) != GridCubeSide::None) {
    color.a = 0.0f;
  }
  GridCube_ColorWasSet(self, color);
}

// FloatFX may re-enable a renderer when a motion variant activates.
// Keep its output suppressed without disabling the animation controller
// or searching the full hierarchy again. Cheap pointer check on set_enabled.
MAKE_HOOK_MATCH(GridCube_Renderer_set_enabled, &::UnityEngine::Renderer::set_enabled,
                void, ::UnityEngine::Renderer* self, bool enabled) {
  if (enabled && !restoringGridCubeRenderers && gridEnvironmentActive &&
      inLevel && EffectShouldRun() && IsTrackedGridCubeRenderer(self)) {
    enabled = false;
    ++gridCubeEnableSuppressed;
    if (gridCubeEnableSuppressed <= 8)
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
                          "GRID_CUBE_BLOCK_REENABLE session=%d count=%d",
                          gameplaySessionId, gridCubeEnableSuppressed);
  }
  GridCube_Renderer_set_enabled(self, enabled);
}

// BeatLineManager uses BeatLine rotation data for the flying HUD in 90/360
// maps. Do not disable the manager or the pooled BeatLine GameObject: both
// would interfere with note callbacks, rotation tracking and pool cleanup.
// Hide ONLY the TubeBloomPrePassLight output after each vanilla update.
// Vanilla Init/ManualUpdate still maintain all beat-line timings and pooling.
// On passthrough OFF, the original update restores its original color.
MAKE_HOOK_MATCH(BeatLine_ManualUpdate, &::GlobalNamespace::BeatLine::ManualUpdate,
                void, ::GlobalNamespace::BeatLine* self, float songTime) {
  BeatLine_ManualUpdate(self, songTime);
  if (!self || !rotationalBeatmapActive || !EffectShouldRun()) return;
  auto bloomLight = self->_tubeBloomPrePassLight;
  if (!bloomLight) return;
  auto color = bloomLight->get_color();
  if (color.a <= 0.0f) return;
  color.a = 0.0f;
  bloomLight->set_color(color);
  ++beatLineSuppressedUpdates;
  if (beatLineSuppressionLogBudget-- > 0) {
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "BEAT_LINE suppressed visual characteristic=%d session=%d count=%d",
                        rotationalCharacteristic, gameplaySessionId, beatLineSuppressedUpdates);
  }
}

// Observe actual normalized energy loss rather than the kind of note event.
// This also captures obstacle drain and bombs. Read the value on both sides of
// Beat Saber's own update so no-fail or zero-change events don't fake damage.
MAKE_HOOK_MATCH(GameEnergyCounter_ProcessEnergyChange,
                &::GlobalNamespace::GameEnergyCounter::ProcessEnergyChange,
                void, ::GlobalNamespace::GameEnergyCounter* self, float energyChange) {
  if (!self || !outlineHealthFlashEnabled || !inLevel || !EffectShouldRun()) {
    GameEnergyCounter_ProcessEnergyChange(self, energyChange);
    return;
  }

  const float before = self->get_energy();
  GameEnergyCounter_ProcessEnergyChange(self, energyChange);
  const float after = self->get_energy();
  if (!std::isfinite(before) || !std::isfinite(after)) return;

  const auto now = std::chrono::steady_clock::now();
  // Only the zero-energy crossing starts the death animation; subsequent
  // energy callbacks cannot restart it or bring back the critical pulse.
  if (!outlineDeathRampActive && !outlineDeathHoldActive &&
      before > 0.0001f && after <= 0.0001f) {
    outlineDeathRampFrom = EvaluateHealthOutlineRed(now);
    outlineDeathRampStartedAt = now;
    outlineDeathRampActive = true;
    outlineDamageFlashActive = false;
    outlineCriticalPulseActive = false;
    outlineRecoveryFadeActive = false;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
        "OUTLINE_HEALTH death energy=%.3f rampFrom=%.3f duration=%.2f",
        after, outlineDeathRampFrom, kOutlineDeathRampDuration);
    // Preserve just the intent until we know the game really shows a failed
    // ResultsViewController. This survives ExitLevel's normal cleanup.
    failureResultsPending = true;
  }
  if (outlineDeathRampActive || outlineDeathHoldActive) {
    if (passthroughLayer && ApplyPassthroughVisualStyle())
      passthroughLayer->SyncToOverlay();
    return;
  }

  const bool critical = after <= 0.35f;
  if (critical && !outlineCriticalPulseActive) {
    outlineCriticalPulseActive = true;
    outlineCriticalPulseStartedAt = now;
    outlineRecoveryFadeActive = false;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
        "OUTLINE_HEALTH critical=1 energy=%.3f", after);
  } else if (!critical && outlineCriticalPulseActive) {
    // Capture the current (possibly combined) flash/pulse before stopping
    // either so the recovery fade has no instant jump to black.
    outlineRecoveryFadeFrom = EvaluateHealthOutlineRed(now);
    outlineRecoveryFadeStartedAt = now;
    outlineRecoveryFadeActive = outlineRecoveryFadeFrom > 0.0001f;
    outlineCriticalPulseActive = false;
    outlineDamageFlashActive = false;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
        "OUTLINE_HEALTH critical=0 energy=%.3f fadeFrom=%.3f",
        after, outlineRecoveryFadeFrom);
  }

  if (after < before - 0.0001f) {
    outlineDamageFlashActive = true;
    outlineDamageFlashStartedAt = now;
    outlineRecoveryFadeActive = false;
    if (outlineHealthEventLogBudget-- > 0)
      __android_log_print(ANDROID_LOG_INFO, "Transparency",
          "OUTLINE_HEALTH loss before=%.3f after=%.3f delta=%.3f",
          before, after, after - before);
  }

  if (passthroughLayer &&
      (outlineDamageFlashActive || outlineCriticalPulseActive ||
       outlineRecoveryFadeActive)) {
    if (ApplyPassthroughVisualStyle())
      passthroughLayer->SyncToOverlay();
  }
}

MAKE_HOOK_MATCH(StandardLevelGameplayManager_Update, &::GlobalNamespace::StandardLevelGameplayManager::Update, void, ::GlobalNamespace::StandardLevelGameplayManager* self) {
  StandardLevelGameplayManager_Update(self);

  // One first pass when scene setup has settled; at most one later retry
  // for delayed HUD/decorative spawns. Previously this did five complete
  // hierarchy scans during the first 12 gameplay frames.
  if (environmentCleanupDelayFrames > 0 && --environmentCleanupDelayFrames == 0) {
    if (EffectShouldRun()) {
      ApplyEffectIfNeeded();
      sceneRefreshPasses = 30;
    }
  } else if (sceneRefreshPasses > 0 && --sceneRefreshPasses == 0 &&
             EffectShouldRun()) {
    ApplyEffectIfNeeded();
  }

  // Scan recently spawned rings only during the first second of each
  // environment load, then stop polling entirely. Restart reopens the window.
  if (inLevel && EffectShouldRun() && RingScanWindowOpen()) {
    ++ringScanTick;
    if ((ringScanTick % 30) == 0) HideGameplayTrackLaneRings();
  }

  SubmitOverlayLayerDirectly(songFinishPending ? "LevelFinishStandardUpdate" :
                                               "StandardLevelGameplayManager_Update");
}

MAKE_HOOK_MATCH(StandardLevelGameplayManager_HandleSongDidFinish, &::GlobalNamespace::StandardLevelGameplayManager::HandleSongDidFinish, void,
                ::GlobalNamespace::StandardLevelGameplayManager* self) {
  // A completed song may leave gameplay rendered while the finish animation
  // and results transition run. Do NOT restore scenery, disable OVR, or end
  // MapPolicy before the game's original finish handler (which may submit scores).
  if (inLevel && !songFinishPending) {
    songFinishPending = true;
    songFinishStartedAt = std::chrono::steady_clock::now();
    songFinishOverlayTicks = 0;
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "LEVEL_FINISH signaled session=%d passthrough=%d; defer cleanup until OnDestroy",
                        gameplaySessionId, EffectShouldRun());
  } else {
    __android_log_print(ANDROID_LOG_INFO, "Transparency",
                        "LEVEL_FINISH duplicate_or_outside_level session=%d inLevel=%d pending=%d",
                        gameplaySessionId, inLevel, songFinishPending);
  }
  StandardLevelGameplayManager_HandleSongDidFinish(self);
  // Preserve the underlay through the finish callback; the ticker continues
  // submission if StandardLevelGameplayManager.Update stops.
  if (inLevel && EffectShouldRun())
    SubmitOverlayLayerDirectly("LevelFinishCallback");
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LEVEL_FINISH callback returned session=%d inLevel=%d pending=%d",
                      gameplaySessionId, inLevel, songFinishPending);
}

MAKE_HOOK_MATCH(StandardLevelGameplayManager_OnDestroy, &::GlobalNamespace::StandardLevelGameplayManager::OnDestroy, void, ::GlobalNamespace::StandardLevelGameplayManager* self) {
  AndroidInfo("EXIT_TRACE OnDestroy BEFORE cleanup");
  // OnDestroy is the first normal teardown opportunity, not song finish.
  // Preserve the existing freeze guard and restoration sequence.
  __android_log_print(ANDROID_LOG_INFO, "Transparency",
                      "LEVEL_FINISH OnDestroy session=%d hadFinish=%d",
                      gameplaySessionId, songFinishPending);
  FreezeGuard::Arm(gameplaySessionId);
  ExitLevel("OnDestroy");
  AndroidInfo("EXIT_TRACE OnDestroy BEFORE original");
  StandardLevelGameplayManager_OnDestroy(self);
  AndroidInfo("EXIT_TRACE OnDestroy AFTER original");
}

// Loads the config from disk using our modInfo, then returns it for use
// other config tools such as config-utils don't use this config, so it can be
// removed if those are in use
// Called at the early stages of game loading
MOD_EXTERN_FUNC void setup(CModInfo *info) noexcept {
  AndroidInfo("setup entered");
  *info = modInfo.to_c();

  getModConfig().Init(modInfo);
  gameplayPassthroughEnabled = ReadEnabledConfig();
  menuPassthroughEnabled = getModConfig().MenuEnabled.GetValue();
  outlineEffectEnabled = getModConfig().OutlineEffect.GetValue();
  outlineRed = std::clamp(getModConfig().OutlineRed.GetValue(), 0.0f, 1.0f);
  outlineGreen = std::clamp(getModConfig().OutlineGreen.GetValue(), 0.0f, 1.0f);
  outlineBlue = std::clamp(getModConfig().OutlineBlue.GetValue(), 0.0f, 1.0f);
  outlineHealthFlashEnabled = getModConfig().OutlineHealthFlash.GetValue();
  EnforceExclusiveOutlineConfig("setup");
  colorSettings.mode = static_cast<SeeThroughColor::Mode>(
      std::clamp(getModConfig().ColorMode.GetValue(), 0, 2));
  colorSettings.rgbRed = std::clamp(getModConfig().RgbRed.GetValue(), 0.0f, 2.0f);
  colorSettings.rgbGreen = std::clamp(getModConfig().RgbGreen.GetValue(), 0.0f, 2.0f);
  colorSettings.rgbBlue = std::clamp(getModConfig().RgbBlue.GetValue(), 0.0f, 2.0f);
  colorSettings.hslHue = std::clamp(getModConfig().HslHue.GetValue(), -180.0f, 180.0f);
  colorSettings.hslSaturation = std::clamp(getModConfig().HslSaturation.GetValue(), 0.0f, 2.0f);
  colorSettings.hslLightness = std::clamp(getModConfig().HslLightness.GetValue(), -1.0f, 1.0f);
  colorSettings.hsvHue = std::clamp(getModConfig().HsvHue.GetValue(), -180.0f, 180.0f);
  colorSettings.hsvSaturation = std::clamp(getModConfig().HsvSaturation.GetValue(), 0.0f, 2.0f);
  colorSettings.hsvValue = std::clamp(getModConfig().HsvValue.GetValue(), 0.0f, 2.0f);
  colorSettings.brightness = ReadFloatConfig(kBrightnessConfigKey, kDefaultPassthroughBrightness, -1.0f, 1.0f);
  colorSettings.contrast = ReadFloatConfig(kContrastConfigKey, kDefaultPassthroughContrast, -1.0f, 1.0f);
  SeeThroughColor::SetSettings(colorSettings);

  // File logging
  Paper::Logger::RegisterFileContextId(PaperLogger.tag);

  PaperLogger.info("Completed setup!");
}

// Called later on in the game loading - a good time to install function hooks
MOD_EXTERN_FUNC void late_load() noexcept {
  AndroidInfo("late_load entered");
  FreezeGuard::SetEnabled(true); // Freeze recovery is always enabled. No user toggle.
  MapPolicy::Initialize(getModConfig().AllowProtectedMaps.GetValue(), nullptr);
  i2c::functions::initialize();
  custom_types::Register::AutoRegister();

  PaperLogger.info("Installing hooks...");

  INSTALL_HOOK(PaperLogger, MainMenuViewController_DidActivate);
  INSTALL_HOOK(PaperLogger, ResultsViewController_DidActivate);
  INSTALL_HOOK(PaperLogger, ResultsViewController_DidDeactivate);
  INSTALL_HOOK(PaperLogger, GameplayCoreInstaller_InstallBindings);
  INSTALL_HOOK(PaperLogger, EnvironmentSceneSetup_InstallBindings);
  INSTALL_HOOK(PaperLogger, GridCube_Renderer_set_enabled);
  INSTALL_HOOK(PaperLogger, GridCube_ColorWasSet);
  INSTALL_HOOK(PaperLogger, BeatLine_ManualUpdate);
  INSTALL_HOOK(PaperLogger, GameEnergyCounter_ProcessEnergyChange);
  INSTALL_HOOK(PaperLogger, StandardLevelGameplayManager_Update);
  INSTALL_HOOK(PaperLogger, StandardLevelGameplayManager_HandleSongDidFinish);
  INSTALL_HOOK(PaperLogger, StandardLevelGameplayManager_OnDestroy);
  INSTALL_HOOK(PaperLogger, OVROverlay_CreateLayer);
  INSTALL_HOOK(PaperLogger, OVROverlay_SubmitLayer);
  AndroidInfo("hooks installed");

  RegisterGameplaySetupToggle();
  BSML::Register::RegisterMainMenu<
      SeeThroughRuntime::CustomizationFlowCoordinator*>(
      "SeeThrough", "Customize passthrough appearance");

  PaperLogger.info("Installed all hooks!");
  AndroidInfo("late_load completed");
}

// Export a tiny, thread-safe ABI. Consumers must not dereference Unity/IL2CPP
// objects on their render thread to determine the current passthrough mode.
extern "C" __attribute__((visibility("default")))
int SeeThrough_IsPassthroughEnabledForCurrentScene() noexcept {
  return publishedPassthroughForScene.load(std::memory_order_acquire);
}

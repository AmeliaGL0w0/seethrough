# Transparency — preliminary Quest 1.45.3 source port

**Status: source-level port, NOT compiled or headset-tested.** This is not an installable `.qmod` and should not be described as one.

This patcher targets the public [Lazycoder744/Transparency](https://github.com/Lazycoder744/Transparency) repository at its October 2026 state. It preserves the mod's passthrough underlay, renderer filtering, and BSML gameplay tab, while moving the build to the Beat Saber Quest `1.45.3_30054` codegen and current native dependencies.

## Apply and build

1. Install Git, Python 3, PowerShell (`pwsh`), Quest Package Manager (`qpm`), Ninja, CMake, and a working Android NDK r29. If you already have a working Quest modding environment, use it.
2. Clone the original mod: `git clone https://github.com/Lazycoder744/Transparency.git`.
3. Run this project's patch script against that directory:
   `python apply_port.py /path/to/Transparency` (on Windows, use e.g. `python apply_port.py C:\\path\\to\\Transparency`).
4. In the Transparency directory, run `qpm restore`. This regenerates `qpm.shared.json` using modern dependencies.
5. Run `qpm s build` to compile and `qpm s qmod` to package. The latter can trigger another build by design.
6. Only install the resulting QMOD on a *modded Quest Beat Saber 1.45.3_30054* with Scotland2 and required core dependencies.

The script saves `.pre1453` backups beside modified files, and `qpm.shared.json.pre1453` for the previous lockfile.

## Changes

- `qpm.json`: BS 1.45.3 codegen (`^4503.0.0`), beatsaber-hook `^9.3.0`, BSML `^0.6.5`, custom-types `^0.21.2`, paper `^4.8.0`, Scotland2 `^0.1.7`, NDK 29.
- `mod.json` and `mod.template.json`: target exact Quest game build `1.45.3_30054`, bump mod version to `0.2.0`. Update dependency constraints and release fallback URLs.
- `cmake/targets/quest.cmake`: replace old Unity 2021 and `NEED_UNSAFE_CSHARP` preprocessor flags with Unity 6 / 6.3 flags.
- `src/main.cpp`: remove use of the now-absent `OVRManager::get/set_eyeFovPremultipliedAlphaModeEnabled` API and associated state/logging. Existing camera transparent clear path remains in place.
- Invalidate old `qpm.shared.json` lock; restored 1.40.6 dependencies must never be mixed with the new codegen.

## Validation / risks

Verified against publicly available Quest 1.45.x generated header definitions: `OVRManager::InitializeInsightPassthrough`, `UpdateInsightPassthrough`, `OVRPassthroughLayer::SetBrightnessContrastSaturation` and `SyncToOverlay`, `OVROverlay::CreateLayer` / `SubmitLayer`, and `StandardLevelGameplayManager::Update` and `HandleSongDidFinish` still exist. Old alpha-mode accessors are absent.

**Not validated:** build success with locally resolved exact QPM packages; manifest QMOD installation; compositor passthrough visibility; camera permission; gameplay UI on headset. The original mod directly manipulates OVROverlay underlays, and Meta's runtime may reject this regardless of C++ compilation. Changing only package versions is not sufficient proof of runtime compatibility.

If compile fails, send the *first* compiler errors from the fresh build. If it builds but shows no passthrough, record `adb logcat -s Transparency:I '*:S'`, check MBF's passthrough permission and repatch the APK (per the original README), and inspect `CreateLayer`/`SubmitLayer` results. Do not report a working 1.45.3 port until headset-tested.

Original project license: MIT. The script is provided under MIT terms as well.

## Real compilation attempt and remote build alternative

See `BUILD-ATTEMPT.txt` for the actual local build attempt. It was blocked by missing QPM/Android NDK and network DNS restrictions, **not by compiler diagnostics**. See `GITHUB-ACTIONS.md` and `.github/workflows/compile-quest-1453.yml` for an untested remote build workflow that attempts a real compilation in GitHub Actions and uploads logs on failure.


## v2 patcher (fix for `removed OVRManager alpha API: ... got 0`)

The first version assumed that an entire multiline C++ block was byte-for-byte
identical to a hardcoded string. The currently published function still uses the
old eye-FOV API, but this text comparison failed during the **patch step**.

`apply_port.py` v2 replaces the uniquely identified
`SetOvrManagerPassthroughEnabled()` function, keeping its 1.45.3 passthrough
request logic without the removed eye-FOV API. It checks that expected markers
are present and leaves the files untouched if validation fails. This is **not**
a claim that the resulting mod compiles or works at runtime.

The GitHub Actions workflow now runs five local regression tests before patching
and uploads the patch, dependency, and compilation logs where available.

To update a repository that contains the old port scripts, replace **both**
`apply_port.py` and `.github/workflows/compile-quest-1453.yml` from this archive
(and add `tests/test_port.py`), commit them, and rerun the GitHub Actions job.
You do not need to modify the cloned `upstream/` folder manually.

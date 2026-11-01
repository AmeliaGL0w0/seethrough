# Transparency — Quest 1.45.3 baseline

Port of LazyCoder744's Transparency, targeting **Beat Saber Quest `1.45.3_30054`**. This clean baseline retains the existing passthrough, renderer filtering, and gameplay setup UI logic; no new object-removal or lighting behavior has been added.

## Build

Requires QPM, PowerShell (`pwsh`), Ninja, CMake, and Android NDK 29. QPM can install/select the NDK from `qpm.json`.

```sh
qpm restore
pwsh ./scripts/build.ps1 -clean
qpm qmod manifest
pwsh ./scripts/createqmod.ps1 Transparency
```

The resulting package is `Transparency.qmod`. Source-level changes for 1.45.3 include BS-Hook 9 API migration, config-utils 3, Unity 6 definitions and the matching `bs-cordl` 4503 headers. Configuration values retain the original JSON keys.

## GitHub Actions

`.github/workflows/build.yml` runs on every branch push, pull request and manual dispatch. After pushing this project to GitHub, open **Actions → Transparency Quest 1.45.3 build**. If the build passes, download the QMOD from its artifacts. Debug and stripped libraries are provided separately.

**Status:** This source is prepared for compilation, but the Android NDK/QPM dependencies are not available in the current local environment. The first GitHub Actions run is the actual cross-compile test; source compatibility and on-headset operation are not yet verified.

## Quest permissions

As in the original mod, allow passthrough headset-camera access through MBF/QuestPatcher and repatch Beat Saber before testing. The `Passthrough Environment` switch is in gameplay setup.

## Credits

Original Transparency by [Lazycoder744](https://github.com/Lazycoder744/Transparency). This work preserves the project's original license and credits.

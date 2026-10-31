#!/usr/bin/env python3
"""Prepare an *unverified* Quest 1.45.3 source port of Lazycoder744/Transparency.

Usage: python3 apply_port.py <checked-out-Transparency-repository>

This script does NOT compile the mod. Requires the original source tree. It is
safe to run again on a previously patched tree. It validates changes in memory
before writing, and backs up any original files as .pre1453 files.
"""

import argparse
import json
from pathlib import Path
import re
import shutil
import sys

GAME_VERSION = "1.45.3_30054"
VERSIONS = {
    "beatsaber-hook": "^9.3.0",
    "scotland2": "^0.1.7",
    "bs-cordl": "^4503.0.0",
    "paper2_scotland2": "^4.8.0",
    "bsml": "^0.6.5",
    "custom-types": "^0.21.2",
    "tinyxml2": "^10.0.0",
}
RELEASES = {
    "beatsaber-hook": "https://github.com/QuestPackageManager/beatsaber-hook/releases/download/v9.3.0/beatsaber-hook.qmod",
    "paper2_scotland2": "https://github.com/Fernthedev/paperlog/releases/download/v4.8.0/paper2_scotland2.qmod",
    "bsml": "https://github.com/bsq-ports/Quest-BSML/releases/download/v0.6.5/BSML.qmod",
    "custom-types": "https://github.com/QuestPackageManager/Il2CppQuestTypePatching/releases/download/v0.21.2/CustomTypes.qmod",
    "tinyxml2": "https://github.com/MillzyDev/NDK-tinyxml2/releases/download/v10.0.0/tinyxml2.qmod",
}

# Replace one known function, not a character-for-character multiline block.
# This also avoids the line-ending / formatting problem in the v1 patcher.
ORIGINAL_FUNCTION = re.compile(
    r"(?ms)^void SetOvrManagerPassthroughEnabled\(bool enabled\)\s*\{"
    r".*?(?=^void SetPassthroughVisible\(bool visible\)\s*\{)"
)
NEW_FUNCTION = '''void SetOvrManagerPassthroughEnabled(bool enabled) {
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

'''

ALPHA_GLOBALS = (
    "eyeFovAlphaModeStateCaptured",
    "originalEyeFovAlphaModeEnabled",
    "lastEyeFovAlphaTarget",
)


def replace_once(text: str, old: str, new: str, label: str) -> str:
    if new in text and old not in text:
        return text  # already ported
    count = text.count(old)
    if count != 1:
        raise ValueError(f"{label}: expected exactly one matching string, got {count}")
    return text.replace(old, new, 1)


def save(path: Path, content: str):
    old = path.read_text(encoding="utf-8")
    if old == content:
        print(f"already up to date: {path}")
        return
    backup = path.with_name(path.name + ".pre1453")
    if not backup.exists():
        shutil.copy2(path, backup)
    path.write_text(content, encoding="utf-8")
    print(f"updated: {path}")


def port_source(text: str) -> str:
    matches = list(ORIGINAL_FUNCTION.finditer(text))
    if len(matches) != 1:
        raise ValueError(
            "could not uniquely identify SetOvrManagerPassthroughEnabled() "
            "followed by SetPassthroughVisible(); upstream structure changed"
        )
    original = matches[0].group(0)
    # Don't replace an unrelated version of this function if upstream changes.
    necessary = (
        "ovrManagerPassthroughRequested",
        "originalOvrManagerPassthroughEnabled",
        "UpdateInsightPassthrough",
    )
    if any(s not in original for s in necessary):
        raise ValueError("OVRManager function no longer contains expected safety markers")
    text = text[: matches[0].start()] + NEW_FUNCTION + text[matches[0].end() :]

    # Unused globals in the 1.45.3 API, remove exact *declarations* only.
    for name in ALPHA_GLOBALS:
        declaration = re.compile(
            rf"(?m)^[ \t]*bool[ \t]+{re.escape(name)}[ \t]*=[ \t]*false;[ \t]*\n"
        )
        text, n = declaration.subn("", text)
        if n > 1:
            raise ValueError(f"found multiple declarations of {name}")
        if re.search(rf"\b{re.escape(name)}\b", text):
            raise ValueError(f"unexpected use of obsolete variable {name} outside replaced function")

    if "get_eyeFovPremultipliedAlphaModeEnabled(" in text or "set_eyeFovPremultipliedAlphaModeEnabled(" in text:
        raise ValueError("obsolete alpha method still referenced elsewhere in source")
    return text


def port_qpm(doc):
    deps = doc["dependencies"]
    for dependency in deps:
        dep_id = dependency["id"]
        if dep_id in VERSIONS:
            dependency["versionRange"] = VERSIONS[dep_id]
    doc["info"]["version"] = "0.2.0"
    doc["workspace"]["ndk"] = "^29.0.14206865"
    return doc


def port_mod(doc):
    doc["version"] = "0.2.0"
    doc["packageVersion"] = GAME_VERSION
    for dependency in doc.get("dependencies", []):
        dep_id = dependency["id"]
        if dep_id in VERSIONS:
            dependency["version"] = VERSIONS[dep_id]
        if dep_id in RELEASES:
            dependency["downloadIfMissing"] = RELEASES[dep_id]
    return doc


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("repository", type=Path)
    args = ap.parse_args()
    repo = args.repository.expanduser().resolve()
    paths = {
        "main": repo / "src/main.cpp",
        "qpm": repo / "qpm.json",
        "cmake": repo / "cmake/targets/quest.cmake",
        "mod": repo / "mod.json",
        "template": repo / "mod.template.json",
    }
    missing = [str(p) for p in paths.values() if not p.is_file()]
    if missing:
        ap.error("missing upstream source files: " + ", ".join(missing))

    # All transformations and checks are performed *before* any files are saved.
    main_txt = port_source(paths["main"].read_text(encoding="utf-8"))
    qpm = port_qpm(json.loads(paths["qpm"].read_text(encoding="utf-8")))
    mod = port_mod(json.loads(paths["mod"].read_text(encoding="utf-8")))
    template = json.loads(paths["template"].read_text(encoding="utf-8"))
    template["version"] = "0.2.0"
    template["packageVersion"] = GAME_VERSION
    cmake = paths["cmake"].read_text(encoding="utf-8")
    cmake = replace_once(
        cmake,
        "add_compile_definitions(UNITY_2021)\nadd_compile_definitions(NEED_UNSAFE_CSHARP)",
        "add_compile_definitions(UNITY_6)\nadd_compile_definitions(UNITY_6_3)",
        "Unity 6 compile definitions",
    )

    save(paths["main"], main_txt)
    save(paths["qpm"], json.dumps(qpm, indent=2, ensure_ascii=False) + "\n")
    save(paths["mod"], json.dumps(mod, indent=2, ensure_ascii=False) + "\n")
    save(paths["template"], json.dumps(template, indent=2, ensure_ascii=False) + "\n")
    save(paths["cmake"], cmake)

    lockfile = repo / "qpm.shared.json"
    if lockfile.exists():
        backup = repo / "qpm.shared.json.pre1453"
        if not backup.exists():
            shutil.move(str(lockfile), str(backup))
        else:
            lockfile.unlink()
        print("invalidated pre-1.45 QPM lockfile; use qpm restore")
    print("Patch succeeded. Next: qpm restore && qpm s qmod")
    print("This is a source port and has NOT been compile-tested or Quest-tested.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, json.JSONDecodeError) as exc:
        sys.exit(f"error: {exc}")

#!/usr/bin/env python3
"""Apply an initial Beat Saber Quest 1.45.3 source port to Lazycoder744/Transparency.

Usage: python apply_port.py path/to/Transparency
Requires an unmodified checkout of github.com/Lazycoder744/Transparency at its
October 2026 main branch. Makes .pre1453 backups and invalidates the QPM lock.
"""
import argparse
import json
from pathlib import Path
import shutil
import sys

GAME_VERSION = '1.45.3_30054'
VERSIONS = {
    'beatsaber-hook': '^9.3.0',
    'scotland2': '^0.1.7',
    'bs-cordl': '^4503.0.0',
    'paper2_scotland2': '^4.8.0',
    'bsml': '^0.6.5',
    'custom-types': '^0.21.2',
    'tinyxml2': '^10.0.0',
}
RELEASES = {
    'beatsaber-hook': 'https://github.com/QuestPackageManager/beatsaber-hook/releases/download/v9.3.0/beatsaber-hook.qmod',
    'paper2_scotland2': 'https://github.com/Fernthedev/paperlog/releases/download/v4.8.0/paper2_scotland2.qmod',
    'bsml': 'https://github.com/bsq-ports/Quest-BSML/releases/download/v0.6.5/BSML.qmod',
    'custom-types': 'https://github.com/QuestPackageManager/Il2CppQuestTypePatching/releases/download/v0.21.2/CustomTypes.qmod',
    'tinyxml2': 'https://github.com/MillzyDev/NDK-tinyxml2/releases/download/v10.0.0/tinyxml2.qmod',
}


def replace_once(text, old, new, label):
    n = text.count(old)
    if n != 1:
        raise ValueError(f'{label}: expected one original text block, got {n}; checkout may have changed')
    return text.replace(old, new, 1)


def save(path, content):
    old = path.read_text(encoding='utf-8')
    if old == content:
        return
    backup = path.with_name(path.name + '.pre1453')
    if not backup.exists():
        shutil.copy2(path, backup)
    path.write_text(content, encoding='utf-8')
    print(f'updated {path}')


def port_source(text):
    # Unity 6/Meta SDK no longer exports the eye-FOV premultiplied alpha getter/setter.
    # The mod already sets camera background alpha=0, which is the supported path.
    text = replace_once(text, 'bool eyeFovAlphaModeStateCaptured = false;\n', '', 'alpha capture flag')
    text = replace_once(text, 'bool originalEyeFovAlphaModeEnabled = false;\n', '', 'alpha original flag')
    text = replace_once(text, 'bool lastEyeFovAlphaTarget = false;\n', '', 'alpha last target flag')
    text = replace_once(text, '  bool eyeFovAlphaTarget = enabled;\n', '', 'alpha target variable')
    text = replace_once(text, '''
  if (enabled && !eyeFovAlphaModeStateCaptured) {
    originalEyeFovAlphaModeEnabled = ::GlobalNamespace::OVRManager::get_eyeFovPremultipliedAlphaModeEnabled();
    eyeFovAlphaModeStateCaptured = true;
  } else if (!enabled && eyeFovAlphaModeStateCaptured) {
    eyeFovAlphaTarget = originalEyeFovAlphaModeEnabled;
  }
  ::GlobalNamespace::OVRManager::set_eyeFovPremultipliedAlphaModeEnabled(eyeFovAlphaTarget);
''', '\n', 'removed OVRManager alpha API')
    text = replace_once(text, '''  if (!ovrManagerTargetLogged || lastOvrManagerTarget != targetState || lastEyeFovAlphaTarget != eyeFovAlphaTarget) {
    ovrManagerTargetLogged = true;
    lastOvrManagerTarget = targetState;
    lastEyeFovAlphaTarget = eyeFovAlphaTarget;
    __android_log_print(ANDROID_LOG_INFO, "Transparency", "OVRManager passthrough target=%d alphaTarget=%d manager=%d original=%d originalAlpha=%d", targetState,
                        eyeFovAlphaTarget, hasManager, originalOvrManagerPassthroughEnabled, originalEyeFovAlphaModeEnabled);
    PaperLogger.info("OVRManager passthrough target={}, alphaTarget={}, manager={}, original={}, originalAlpha={}", targetState, eyeFovAlphaTarget, hasManager,
                     originalOvrManagerPassthroughEnabled, originalEyeFovAlphaModeEnabled);
  }
  if (!enabled) {
    ovrManagerStateCaptured = false;
    eyeFovAlphaModeStateCaptured = false;
  }
''', '''  if (!ovrManagerTargetLogged || lastOvrManagerTarget != targetState) {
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
''', 'OVRManager alpha logging and restoration')
    assert 'eyeFov' not in text
    return text


def port_qpm(doc):
    for dependency in doc['dependencies']:
        dep_id = dependency['id']
        if dep_id in VERSIONS:
            dependency['versionRange'] = VERSIONS[dep_id]
    doc['info']['version'] = '0.2.0'
    doc['workspace']['ndk'] = '^29.0.14206865'
    return doc


def port_mod(doc):
    doc['version'] = '0.2.0'
    doc['packageVersion'] = GAME_VERSION
    for dependency in doc.get('dependencies', []):
        dep_id = dependency['id']
        if dep_id in VERSIONS:
            dependency['version'] = VERSIONS[dep_id]
        # Repo's old URL fallback still points to pre-1.45 modules.
        # Use the newer public release locations as fallback links.
        if dep_id in RELEASES:
            dependency['downloadIfMissing'] = RELEASES[dep_id]
    return doc


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('repository', type=Path)
    args = ap.parse_args()
    repo = args.repository.expanduser().resolve()
    main_path = repo / 'src/main.cpp'
    qpm_path = repo / 'qpm.json'
    cmake_path = repo / 'cmake/targets/quest.cmake'
    mod_path = repo / 'mod.json'
    tmpl_path = repo / 'mod.template.json'
    files = [main_path, qpm_path, cmake_path, mod_path, tmpl_path]
    missing = [str(p) for p in files if not p.is_file()]
    if missing:
        ap.error('expected the original Transparency checkout; missing: ' + ', '.join(missing))

    # Do all checks before writing any files.
    main_txt = port_source(main_path.read_text(encoding='utf-8'))
    qpm = port_qpm(json.loads(qpm_path.read_text(encoding='utf-8')))
    mod = port_mod(json.loads(mod_path.read_text(encoding='utf-8')))
    tmpl = json.loads(tmpl_path.read_text(encoding='utf-8'))
    tmpl['version'] = '0.2.0'
    tmpl['packageVersion'] = GAME_VERSION
    cmake = cmake_path.read_text(encoding='utf-8')
    cmake = replace_once(cmake, 'add_compile_definitions(UNITY_2021)\nadd_compile_definitions(NEED_UNSAFE_CSHARP)',
                         'add_compile_definitions(UNITY_6)\nadd_compile_definitions(UNITY_6_3)', 'Unity 6 preprocessor macros')

    save(main_path, main_txt)
    save(qpm_path, json.dumps(qpm, indent=2, ensure_ascii=False) + '\n')
    save(mod_path, json.dumps(mod, indent=2, ensure_ascii=False) + '\n')
    save(tmpl_path, json.dumps(tmpl, indent=2, ensure_ascii=False) + '\n')
    save(cmake_path, cmake)

    lockfile = repo / 'qpm.shared.json'
    if lockfile.exists():
        backup = repo / 'qpm.shared.json.pre1453'
        if not backup.exists():
            shutil.move(str(lockfile), str(backup))
        else:
            lockfile.unlink()
        print('invalidated old QPM restored dependency lockfile; run qpm restore')
    print('Source port prepared. Next: qpm restore, qpm s build, qpm s qmod.')
    print('This has NOT been compiled or tested against a Quest 1.45.3 installation.')


if __name__ == '__main__':
    try:
        main()
    except (ValueError, KeyError, json.JSONDecodeError) as exc:
        sys.exit(f'error: {exc}')

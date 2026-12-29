"""Validate SeeThrough, the installed GT QPKG and optionally the matching GT QMOD."""
import argparse
import json
from pathlib import Path
import subprocess
import zipfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("gt_qmod", type=Path, nargs="?")
args = parser.parse_args()
config = json.loads((root / "qpm2.json").read_bytes())
lock = json.loads((root / "qpm2.shared.json").read_bytes())["restoredDependencies"]
st = root / "build/libtransparency.so"
gt = root / "extern/libs/libgraphicstweaks.so"
callback = "GraphicsTweaks_OnSeeThroughPassthroughChanged"
query = "SeeThrough_IsPassthroughEnabledForCurrentScene"


def inspect(library, *command):
    return subprocess.check_output([*command, library], text=True)


def symbols(library, mode):
    return {line.split()[-1] for line in inspect(library, "nm", "-D", mode).splitlines() if line.strip()}


def check_archive(archive, library, mod_id, version):
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        info = json.loads(z.read("mod.json"))
        assert info["id"] == mod_id and info["version"] == version
        assert info["packageId"] == "com.beatgames.beatsaber"
        assert info["packageVersion"] == "1.47.0_38915"
        assert info["modloader"] == "Scotland2"
        assert info["modFiles"] == [library.name]
        assert [name for name in z.namelist() if name.endswith(".so")] == [library.name]
        assert z.read(library.name) == library.read_bytes()
        deps = {d["id"]: d for d in info["dependencies"]}
        assert len(deps) == len(info["dependencies"])
        return deps


deps = check_archive(root / config["qmod"]["output"], st, "transparency", config["version"])
for name, dep in config["dependencies"].items():
    if dep["qmod"] == "required":
        assert deps[name]["required"] and deps[name]["version"] == dep["versionRange"], name
        assert deps[name].get("downloadIfMissing"), name
assert deps["graphicstweaks"]["version"] == "^0.2.3"
linked = inspect(st, "readelf", "-d")
assert "Shared library: [libbsml.so]" in linked
assert "Shared library: [libgraphicstweaks.so]" in linked
assert "libtransparency.so" not in inspect(gt, "readelf", "-d")
assert callback in symbols(st, "--undefined-only")
assert {"setup", "late_load", query} <= symbols(st, "--defined-only")
assert {callback, "GT_GetStateV1", "GT_SetOverridesV1", "GT_ClearOverridesV1"} <= symbols(gt, "--defined-only")
if args.gt_qmod:
    gt_deps = check_archive(args.gt_qmod, gt, "graphicstweaks", lock["graphicstweaks"]["restoredVersion"])
    assert "transparency" not in gt_deps
print("Verified SeeThrough", config["version"], "with GraphicsTweaks", lock["graphicstweaks"]["restoredVersion"])

"""Exercise discovery and launch target construction without opening Steam."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def manifest(root, app, title, flags=4, declared=None, folder="Installed"):
    apps = root / "steamapps"
    (apps / "common" / "Installed").mkdir(parents=True, exist_ok=True)
    (apps / f"appmanifest_{app}.acf").write_text(
        f'"AppState" {{ "appid" "{declared or app}" "name" "{title}" '
        f'"installdir" "{folder}" "StateFlags" "{flags}" '
        '"UserConfig" { "name" "Ignored" } }', encoding="utf-8")


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    other = root / "Second drive"
    manifest(root, 42, "Beta")
    manifest(other, 42, "Beta")
    manifest(other, 23, "Alpha", flags=6)
    manifest(root, 55, "Missing", folder="Removed")
    manifest(root, 56, "Incomplete", flags=2)
    manifest(root, 57, "Mismatch", declared="58")
    manifest(root, 59, "Invalid", declared="59/launch")
    manifest(root, 60, "Invalid directory", folder="..")
    manifest(root, 228980, "Shared runtime")
    apps = root / "steamapps"
    (apps / "appmanifest_70.acf").write_text('"AppState" { "appid" "70"')
    (apps / "libraryfolders.vdf").write_text(
        '"libraryfolders" { "1" { "path" ' + json.dumps(str(other), ensure_ascii=False)
        + ' "apps" { "99" "123" } } }', encoding="utf-8")
    cache = root / "appcache" / "librarycache" / "23" / "hash"
    cache.mkdir(parents=True)
    (cache / "header.jpg").write_bytes(b"invalid")
    output = subprocess.check_output([sys.argv[1], "--check-steam", str(root)], text=True)
    assert output.splitlines() == [
        "steam://rungameid/23 | Alpha | 0",
        "steam://rungameid/42 | Beta | 0",
    ], output
    print("Steam discovery and launch targets passed")

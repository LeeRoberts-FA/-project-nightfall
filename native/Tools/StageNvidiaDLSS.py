"""Stage the official NVIDIA UE 5.8 DLSS Super Resolution plugins locally."""
import argparse
import json
from pathlib import Path, PurePosixPath
import shutil
import stat
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PLUGINS = ("DLSS", "StreamlineNGXCommon")


def read_plugin(archive, plugin):
    prefix = f"Plugins/{plugin}/"
    descriptor = json.loads(archive.read(f"{prefix}{plugin}.uplugin"))
    if descriptor.get("CreatedBy") != "NVIDIA" or not descriptor.get("EngineVersion", "").startswith("5.8."):
        raise ValueError(f"{plugin} is not an NVIDIA plugin for Unreal Engine 5.8.")
    if plugin == "DLSS" and not any(module["Name"] == "DLSSBlueprint" for module in descriptor["Modules"]):
        raise ValueError("The archive does not contain the DLSS Super Resolution API.")
    return descriptor, [entry for entry in archive.infolist()
                        if entry.filename.startswith(prefix) and not entry.is_dir()]


def stage(archive_path, root=ROOT):
    output = root / "Plugins"
    scratch = root / "Saved"
    scratch.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive_path) as archive, tempfile.TemporaryDirectory(dir=scratch) as temp:
        staged = Path(temp)
        moves = []
        for plugin in PLUGINS:
            descriptor, entries = read_plugin(archive, plugin)
            destination = output / plugin
            prefix = f"Plugins/{plugin}/"
            for entry in entries:
                relative = PurePosixPath(entry.filename[len(prefix):])
                if relative.is_absolute() or ".." in relative.parts or "\\" in str(relative) or ":" in str(relative) \
                        or stat.S_ISLNK(entry.external_attr >> 16):
                    raise ValueError(f"Invalid archive entry for {plugin}.")
                target = staged / plugin / relative
                if destination.exists():
                    existing = destination / relative
                    if not existing.is_file() or existing.stat().st_size != entry.file_size:
                        raise ValueError(f"The local {plugin} installation differs from this archive.")
                else:
                    target.parent.mkdir(parents=True, exist_ok=True)
                    with archive.open(entry) as source, target.open("wb") as dest:
                        shutil.copyfileobj(source, dest)
            if destination.exists():
                present = json.loads((destination / f"{plugin}.uplugin").read_text(encoding="utf-8-sig"))
                if present.get("VersionName") != descriptor.get("VersionName"):
                    raise ValueError(f"The local {plugin} version differs from this archive.")
            else:
                moves.append((staged / plugin, destination))
        output.mkdir(parents=True, exist_ok=True)
        for source, dest in moves:
            source.rename(dest)
    print("NVIDIA DLSS and StreamlineNGXCommon are staged in the local Unreal project.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="Official UE 5.8 NVIDIA DLSS plugin archive.")
    args = parser.parse_args()
    stage(args.archive.resolve())


if __name__ == "__main__":
    main()

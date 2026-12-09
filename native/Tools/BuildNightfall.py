"""Build, test, package or launch the Blackwater Signal Unreal project."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile
from datetime import datetime

from StageNvidiaDLSS import stage as stage_dlss

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parent
PROJECT = ROOT / "ProjectNightfall.uproject"
ART = ROOT / "Saved" / "BuildInputs"
MAP = "/Game/Nightfall/Maps/Blackwater"
WINDOWS = platform.system() == "Windows"
TARGET = "Win64" if WINDOWS else "Linux"
THREATS = ("Recruit", "Veteran", "Nightmare")
SURFACES = ("asphalt", "brick", "concrete")
LAYERS = ("color", "normal", "rough")


def run(*command, env=None):
    args = [str(item) for item in command]
    print("Running", Path(args[0]).name, flush=True)
    subprocess.run(args, cwd=ROOT, env=env, check=True)


def required_program(name, override=None):
    found = override or shutil.which(name)
    if not found or not Path(found).is_file():
        raise RuntimeError(f"{name} was not found. Pass its executable path.")
    return Path(found).resolve()


def digest(path):
    checksum = hashlib.sha256()
    with path.open("rb") as file:
        for chunk in iter(lambda: file.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def art_recipe():
    ids = (digest(ROOT / "Tools" / "AuthorAssets.py"), digest(ROOT / "Tools" / "ArtPalette.json"),
           digest(REPO / "scripts" / "install-assets.cjs"), "png-rgb-v1")
    return hashlib.sha256("".join(ids).encode()).hexdigest()


def expected_inputs(manifest):
    return (["SK_Operative.fbx", "SK_Infected.fbx", "Pulse.wav"]
            + [name + ".fbx" for name in manifest["kit"] + manifest["clips"]]
            + [f"{surface}-{layer}.png" for surface in SURFACES for layer in LAYERS])


def verify_art(folder, enforce_recipe=True):
    manifest = json.loads((folder / "manifest.json").read_text(encoding="utf-8"))
    if manifest.get("schema") != 1 or (enforce_recipe and manifest.get("recipe") != art_recipe()):
        raise ValueError("The Blackwater art pack version differs from the source recipe.")
    paths = expected_inputs(manifest)
    if len(set(paths)) != len(paths) or any(Path(name).name != name for name in paths):
        raise ValueError("Invalid entries in the Blackwater art manifest.")
    if set(paths) != set(manifest.get("sha256", {})):
        raise ValueError("The Blackwater manifest is missing required inputs.")
    for name in paths:
        if digest(folder / name) != manifest["sha256"][name]:
            raise ValueError(f"Checksum does not match for {name}.")
    return len(paths)


def create_art(blender_path, force=False):
    if not force:
        try:
            print(f"Verified {verify_art(ART)} staged art inputs.")
            return
        except (OSError, ValueError, KeyError):
            pass

    blender = required_program("blender", blender_path)
    from PIL import Image

    run(required_program("node"), REPO / "scripts" / "install-assets.cjs")
    ART.mkdir(parents=True, exist_ok=True)
    source = REPO / "public"
    for surface in SURFACES:
        for layer in LAYERS:
            name = f"{surface}-{layer}"
            with Image.open(source / "textures" / (name + ".webp")) as image:
                image.convert("RGB").save(ART / (name + ".png"), compress_level=4)

    script = ROOT / "Tools" / "AuthorAssets.py"
    run(blender, "-b", "--factory-startup", "--python-exit-code", "2",
        "--python", script, "--", "--source", source, "--output", ART)
    manifest_path = ART / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    manifest["recipe"] = art_recipe()
    manifest["sha256"] = {name: digest(ART / name) for name in expected_inputs(manifest)}
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Verified {verify_art(ART)} staged art inputs.")


def engine_root(value):
    root = value or os.environ.get("NIGHTFALL_UE_ROOT")
    if not root:
        raise RuntimeError("Select the Unreal Engine 5.8 installation with --engine or NIGHTFALL_UE_ROOT.")
    location = Path(root).expanduser().resolve()
    build_version = location / "Engine" / "Build" / "Build.version"
    if not build_version.is_file():
        raise RuntimeError(f"Unreal Engine is missing from {location}.")
    version = json.loads(build_version.read_text(encoding="utf-8"))
    if (version["MajorVersion"], version["MinorVersion"]) != (5, 8):
        raise RuntimeError("Blackwater is pinned to Unreal Engine 5.8 for this development build.")
    return location


def editor_path(engine, commandlet=False):
    folder = engine / "Engine" / "Binaries" / TARGET
    name = ("UnrealEditor-Cmd.exe" if commandlet else "UnrealEditor.exe") if WINDOWS else "UnrealEditor"
    return required_program(name, folder / name)


def build_script(engine):
    path = engine / "Engine" / "Build" / "BatchFiles"
    return path / ("Build.bat" if WINDOWS else "Linux/Build.sh")


def import_unreal(engine, directory):
    run(build_script(engine), "ProjectNightfallEditor", TARGET, "Development",
        f"-Project={PROJECT}", "-WaitMutex", "-NoHotReloadFromIDE")
    log = ROOT / "Saved" / "Logs" / "BlackwaterImport.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    log.unlink(missing_ok=True)
    env = dict(os.environ, NIGHTFALL_ART_ROOT=str(directory))
    run(editor_path(engine, commandlet=True), PROJECT, "-run=pythonscript",
        f"-script={ROOT / 'Tools' / 'ImportUnrealAssets.py'}", "-unattended", "-nop4",
        "-nullrhi", "-nosplash", f"-abslog={log}", env=env)
    if not log.is_file() or "NIGHTFALL_EDITOR_IMPORT_READY" not in log.read_text(encoding="utf-8", errors="replace"):
        raise RuntimeError(f"Unreal did not verify the import. See {log}.")


def editor_tests(engine):
    report = ROOT / "Saved" / "Automation"
    index = report / "index.json"
    index.unlink(missing_ok=True)
    run(editor_path(engine, commandlet=True), PROJECT, MAP, "-unattended", "-nop4",
        "-nullrhi", "-nosplash", "-ExecCmds=Automation RunTests Nightfall",
        "-TestExit=Automation Test Queue Empty", f"-ReportExportPath={report}")
    if not index.is_file():
        raise RuntimeError(f"Unreal did not write an automation report to {report}.")
    result = json.loads(index.read_text(encoding="utf-8-sig"))
    passed = result.get("succeeded", 0) + result.get("succeededWithWarnings", 0)
    if result.get("failed", 0) or result.get("notRun", 0) or passed < 2:
        raise RuntimeError(f"Unreal automation did not pass the Blackwater tests. See {index}.")
    print(f"Unreal automation passed {passed} Nightfall tests.")


def prepare(engine, args):
    if args.dlss_archive:
        stage_dlss(args.dlss_archive.resolve())
    if args.art_inputs:
        directory = args.art_inputs.resolve()
        print(f"Verified {verify_art(directory)} supplied art inputs.")
    else:
        create_art(args.blender, args.rebuild_art)
        directory = ART
    import_unreal(engine, directory)
    editor_tests(engine)


def package(engine, args):
    prepare(engine, args)
    output = (args.output or (ROOT / "BuildOutput")).resolve()
    script = engine / "Engine" / "Build" / "BatchFiles" / ("RunUAT.bat" if WINDOWS else "RunUAT.sh")
    run(script, "BuildCookRun", f"-project={PROJECT}", f"-platform={TARGET}", "-clientconfig=Development",
        f"-map={MAP}", "-build", "-cook", "-stage", "-pak", "-iostore", "-archive", f"-archivedirectory={output}",
        "-unattended", "-nop4")
    extension = ".exe" if WINDOWS else ""
    if not any(output.rglob("ProjectNightfall" + extension)):
        raise RuntimeError(f"No Nightfall executable was found in {output}.")
    print("Packaged Nightfall to", output)


def graphics_args(profile, trace):
    if profile == "rtx":
        smi = shutil.which("nvidia-smi")
        if not WINDOWS or not smi:
            raise RuntimeError("The RTX profile needs Windows DirectX 12 and a visible NVIDIA RTX GPU.")
        devices = subprocess.run([smi, "--query-gpu=name", "--format=csv,noheader"], check=True,
            capture_output=True, text=True).stdout
        if "RTX" not in devices.upper():
            raise RuntimeError("nvidia-smi did not report an RTX GPU.")
        render = ["-d3d12", "-ExecCmds=r.Lumen.HardwareRayTracing 1,sg.GlobalIlluminationQuality 3,sg.ReflectionQuality 3"]
    elif profile == "cinematic":
        render = ["-ExecCmds=r.Lumen.HardwareRayTracing 0,sg.GlobalIlluminationQuality 3,sg.ReflectionQuality 3"]
    else:
        render = ["-ExecCmds=r.Lumen.HardwareRayTracing 0,sg.GlobalIlluminationQuality 2,sg.ReflectionQuality 2"]
    if trace:
        destination = ROOT / "Saved" / "Profiling"
        destination.mkdir(parents=True, exist_ok=True)
        filename = datetime.now().strftime("Blackwater-%Y%m%d-%H%M%S.utrace")
        render += ["-trace=cpu,gpu,frame,bookmark,net", "-statnamedevents", f"-tracefile={destination / filename}"]
    return render


def play(engine, args):
    if not (ROOT / "Content" / "Nightfall" / "Maps" / "Blackwater.umap").is_file() and not args.join:
        prepare(engine, args)
    travel = args.join or (MAP + ("?listen" if args.host else ""))
    command = graphics_args(args.graphics, args.trace)
    if args.dlss:
        descriptor = ROOT / "Plugins" / "DLSS" / "DLSS.uplugin"
        if args.graphics != "rtx" or not descriptor.is_file():
            raise RuntimeError("DLSS requires the staged NVIDIA plugin and the RTX graphics profile.")
        command.append("-NightfallDLSS")
    if args.fresh:
        command.append("-NightfallFresh")
    run(editor_path(engine), PROJECT, travel, "-game", "-log", f"-port={args.port}",
        f"-NightfallThreat={args.threat}", *command)


# Baseline reviewed against this exact upstream commit; no fetch, install or cook.
TETCAGE_REVISION = "00a7976a43b7a26fd7f455ea043679f4fc8ea6e2"


def probe_tetcage(args):
    if args.tetcage_sdk is None or args.tetcage_rest is None:
        raise ValueError("tetcage needs --tetcage-sdk and --tetcage-rest")
    sdk = args.tetcage_sdk.resolve(strict=True)

    def git(*command):
        return subprocess.check_output(
            ["git", "-C", str(sdk), *command], text=True, timeout=15
        ).strip()

    if git("rev-parse", "HEAD") != TETCAGE_REVISION or git(
        "status", "--porcelain", "--untracked-files=all", "--", "include"
    ):
        raise ValueError("Use the pinned AMD SDK revision with unchanged include files")
    meshes = [args.tetcage_rest]
    if args.tetcage_frame is not None:
        meshes.append(args.tetcage_frame)
    paths = [p.resolve(strict=True) for p in meshes]
    if any(p.suffix.lower() != ".obj" or not p.is_file() or p.stat().st_size > 8 * 1024**2 for p in paths):
        raise ValueError("Provide regular .obj files no larger than 8 MiB each")
    compiler = required_program("cl" if WINDOWS else "c++", args.tetcage_compiler)
    source = ROOT / "Tools" / "TetCageProbe.cpp"
    headers = sdk / "include"
    with tempfile.TemporaryDirectory(prefix="nightfall-tetcage-") as work:
        exe = Path(work) / ("TetCageProbe.exe" if WINDOWS else "TetCageProbe")
        if WINDOWS:
            flags = ["/nologo", "/std:c++17", "/EHsc", "/O2", f"/I{headers}", f"/Fe{exe}"]
        else:
            flags = ["-std=c++17", "-O2", "-pthread", "-I", str(headers), "-o", str(exe)]
        subprocess.run([str(compiler), *flags, str(source)], cwd=work, check=True, timeout=120)
        output = subprocess.check_output([str(exe), *map(str, paths)], text=True, cwd=work, timeout=60)
        report = json.loads(output)
        report["sdk_revision"] = TETCAGE_REVISION
        geometry = {key: report.pop(key) for key in ("rest_positions", "frame_positions", "tet_indices")}
        if args.output:
            if args.output.suffix.lower() != ".json":
                raise ValueError("Use a new .json path for --output")
            artifact = {
                "schema": 1,
                "inputs_sha256": [digest(path) for path in paths],
                **report,
                **geometry,
            }
            payload = json.dumps(artifact, sort_keys=True, allow_nan=False) + "\n"
            with args.output.open("x", encoding="utf-8") as destination:
                destination.write(payload)
        print(json.dumps(report, sort_keys=True, allow_nan=False))



def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("art", "prepare", "package", "play", "tetcage"))
    parser.add_argument("--engine", type=Path)
    parser.add_argument("--blender", type=Path)
    parser.add_argument("--art-inputs", type=Path)
    parser.add_argument("--rebuild-art", action="store_true")
    parser.add_argument("--dlss-archive", type=Path, help="Stage the official plugin archive during prepare or package.")
    parser.add_argument("--dlss", action="store_true", help="Request NVIDIA DLSS Quality in the RTX profile.")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--graphics", choices=("balanced", "cinematic", "rtx"), default="balanced")
    parser.add_argument("--threat", choices=THREATS, default="Recruit")
    network = parser.add_mutually_exclusive_group()
    network.add_argument("--host", action="store_true")
    network.add_argument("--join", help="Host address, for example 127.0.0.1:7777")
    parser.add_argument("--port", type=int, default=7777)
    parser.add_argument("--trace", action="store_true")
    parser.add_argument("--fresh", action="store_true", help="Play without reading or writing the saved checkpoint.")
    parser.add_argument("--tetcage-sdk", type=Path, help="Local pinned AMD SDK checkout.")
    parser.add_argument("--tetcage-rest", type=Path, help="Unreal/Blender triangulated rest OBJ.")
    parser.add_argument("--tetcage-frame", type=Path, help="Optional matching-topology OBJ frame.")
    parser.add_argument("--tetcage-compiler", type=Path, help="Optional C++ compiler path (cl on Windows).")
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("--port must be between 1 and 65535.")
    try:
        if args.command == "art":
            create_art(args.blender, args.rebuild_art)
        elif args.command == "tetcage":
            probe_tetcage(args)
        else:
            engine = engine_root(args.engine)
            if args.command == "prepare":
                prepare(engine, args)
            elif args.command == "package":
                package(engine, args)
            else:
                play(engine, args)
    except (OSError, RuntimeError, ValueError, KeyError, ImportError, subprocess.SubprocessError) as error:
        print(f"Nightfall: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

"""Audit native asset references against the art naming, without Unreal.

Every /Game/Nightfall/... path and every SM_/M_/AN_/SK_ name in the native C++
and in Content/Data/Blackwater.json must be produced by the names that
Tools/AuthorAssets.py, Tools/ImportUnrealAssets.py and Tools/ArtPalette.json
define. Place() in BlackwaterWorld.cpp returns without logging when a mesh is
missing, and the character and hostile load code skips missing assets silently,
so a renamed or mistyped reference would only show up in Unreal as invisible
actors. This test catches that at review time.

The generated art pack (Saved/BuildInputs/manifest.json) is not committed. When
it is present, its "kit" and "clips" lists are checked against the authoring
names as well. Nothing here imports Unreal or modifies source or assets.

Known limit: chunk and DLC level packages named in BlackwaterChunks.json are
manifest-only registrations (native/README.md: chunk sublevels are not yet
authored), so that manifest is outside this audit.
"""
import ast
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Source"
TOOLS = ROOT / "Tools"
DATA = ROOT / "Content" / "Data" / "Blackwater.json"
ART_MANIFEST = ROOT / "Saved" / "BuildInputs" / "manifest.json"

GAME_PATH = re.compile(r"/Game/Nightfall(?:/[A-Za-z0-9_]+)*(?:\.[A-Za-z0-9_]+)?/?")
ASSET_NAME = re.compile(r"(?<![A-Za-z0-9_])(?:SM|AN|SK|M)_[A-Za-z0-9_]+")
TEXT_LITERAL = re.compile(r'TEXT\("((?:[^"\\]|\\.)*)"\)')
FNAME_CONSTANT = re.compile(r'const\s+FName\s+(\w+)\s*\(\s*TEXT\("([^"]*)"\)\s*\)')
IGNORED_TOKENS = {"NAME_None", "true", "false"}


def read(path):
    return path.read_text(encoding="utf-8")


def assignments(tree):
    """Top-level assignments by name (KIT and CLIPS hold function names, so no literal_eval)."""
    return {node.targets[0].id: node.value for node in tree.body
            if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name)}


def dict_keys(node):
    if not isinstance(node, ast.Dict) or any(not isinstance(k, ast.Constant) or not isinstance(k.value, str)
                                            for k in node.keys):
        raise ValueError("Expected a dict literal with string keys in the authoring script")
    return [k.value for k in node.keys]


def string_constants(tree):
    return {node.value for node in ast.walk(tree) if isinstance(node, ast.Constant) and isinstance(node.value, str)}


def produced_assets():
    """Return ({package path: kind}, manifest rule, asset root) for the importer's output.

    Names come from the authoring script (KIT, CLIPS and the exported FBX/WAV
    file names), the palette, and the importer's asset root and level path.
    AuthorAssets.main writes manifest kit = ["SM_" + name for name in KIT] +
    ["SM_Wreck"] and clips = list(CLIPS); the extra kit files are the SM_*.fbx
    exports that are not KIT entries.
    """
    author = ast.parse(read(TOOLS / "AuthorAssets.py"))
    importer = ast.parse(read(TOOLS / "ImportUnrealAssets.py"))
    authored = assignments(author)
    imported = assignments(importer)
    palette = json.loads(read(TOOLS / "ArtPalette.json"))

    kit = ["SM_" + name for name in dict_keys(authored["KIT"])]
    kit += sorted(value[:-4] for value in string_constants(author)
                  if re.fullmatch(r"SM_\w+\.fbx", value) and value[:-4] not in kit)
    clips = dict_keys(authored["CLIPS"])
    skeletons = sorted(value[:-4] for value in string_constants(author) if re.fullmatch(r"SK_\w+\.fbx", value))
    sounds = sorted(value[:-4] for value in string_constants(author) if re.fullmatch(r"\w+\.wav", value))

    root = ast.literal_eval(imported["ASSETS"])
    produced = {}
    for name in kit:
        produced[root + "/Kit/" + name] = "kit mesh"
    for name in skeletons + clips:
        produced[root + "/Characters/" + name] = "character" if name.startswith("SK_") else "animation"
    for name in palette:
        produced[root + "/Materials/M_" + name] = "material"
    for name in sounds:
        produced[root + "/Audio/" + name] = "sound"
    for node in ast.walk(importer):
        if (isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add)
                and isinstance(node.left, ast.Name) and node.left.id == "ASSETS"
                and isinstance(node.right, ast.Constant) and isinstance(node.right.value, str)
                and node.right.value.startswith("/Maps/")):
            produced[root + node.right.value] = "level"
    return produced, {"schema": 1, "kit": kit, "clips": clips}, root


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def split_arguments(text):
    parts, depth, current = [], 0, ""
    for char in text:
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
        if char == "," and depth == 0:
            parts.append(current.strip())
            current = ""
        else:
            current += char
    parts.append(current.strip())
    return parts


def call_sites(text, function):
    """Yield argument lists of C++ calls to function, skipping its definitions."""
    for match in re.finditer(r"(?<![\w:])" + function + r"\s*\(", text):
        before = text[max(0, match.start() - 40):match.start()]
        if before.rstrip().endswith("::") or re.search(r"\bvoid\s*$", before):
            continue
        depth, index = 1, match.end()
        while index < len(text) and depth:
            depth += {"(": 1, ")": -1}.get(text[index], 0)
            index += 1
        yield split_arguments(text[match.end():index - 1])


def fname_values(expression, constants):
    """Resolve the FName values an argument expression can take (None = unresolved).

    Literals win; otherwise every identifier that names an FName constant in the
    file is taken (covers ternaries such as "I % 3 ? Brick : Concrete").
    """
    literals = TEXT_LITERAL.findall(expression)
    if literals:
        return literals
    values = []
    for identifier in re.findall(r"[A-Za-z_]\w*", expression):
        if identifier in constants:
            values.append(constants[identifier])
        elif identifier in IGNORED_TOKENS:
            continue
        # Other identifiers are loop counters or arithmetic, not asset names.
    return values or [None]


def collect_references():
    """Return (reference, kind, location) tuples from the native C++ and Blackwater.json.

    kind is "path" (a literal /Game/Nightfall path), "name" (a bare SM_/M_/AN_/SK_
    name), "constructed" (BlackwaterWorld builds /Game/Nightfall/Kit/SM_<name> or
    /Game/Nightfall/Materials/M_<name> from a Kit/Box argument) or "unresolved"
    (an argument the audit could not resolve, which always fails).
    """
    references = []
    files = sorted(p for p in SOURCE.rglob("*") if p.suffix in {".cpp", ".h", ".cs"})
    for path in files:
        text = strip_comments(read(path))
        where = path.relative_to(ROOT).as_posix()
        lines = text.splitlines()
        for number, line in enumerate(lines, 1):
            for found in GAME_PATH.findall(line):
                references.append((found, "path", where + ":" + str(number)))
            for literal in TEXT_LITERAL.findall(line):
                if "/Game/" not in literal:
                    for found in ASSET_NAME.findall(literal):
                        references.append((found, "name", where + ":" + str(number)))
        if path.name != "BlackwaterWorld.cpp":
            continue
        constants = dict(FNAME_CONSTANT.findall(text))
        engine_meshes = set()
        mesh_for = re.search(r"MeshFor\(FName Name\)\s*\{(.*?)\n\}", text, re.S)
        if mesh_for:
            for branch in re.finditer(
                    r"if \(Name == (\w+)\)\s*\{\s*Reference = TEXT\(\"(/Engine/[^\"]+)\"\)", mesh_for.group(1)):
                if branch.group(1) in constants:
                    engine_meshes.add(constants[branch.group(1)])
        # Place() is only reached through Kit() (mesh, no material override) and Box()
        # (engine cube, material), so auditing those two call families covers it.
        for function, positions in (("Kit", ((0, "SM_", "Kit"),)),
                                    ("Box", ((0, "M_", "Materials"),))):
            for arguments in call_sites(text, function):
                for index, prefix, folder in positions:
                    location = where + " " + function + "()"
                    if index >= len(arguments):
                        references.append((function + "() call without argument " + str(index), "unresolved", where))
                        continue
                    for value in fname_values(arguments[index], constants):
                        if value is None:
                            references.append(("unresolved " + function + "() argument: " + arguments[index],
                                               "unresolved", where))
                        elif value in {"None", ""} or (prefix == "SM_" and value in engine_meshes):
                            continue
                        else:
                            references.append(("/Game/Nightfall/" + folder + "/" + prefix + value,
                                               "constructed", location))
    data = json.loads(read(DATA))

    def walk(value, trail):
        if isinstance(value, dict):
            for key, item in value.items():
                walk(item, trail + "." + key)
        elif isinstance(value, list):
            for index, item in enumerate(value):
                walk(item, trail + "[" + str(index) + "]")
        elif isinstance(value, str):
            for found in GAME_PATH.findall(value):
                references.append((found, "path", trail))
            if "/Game/" not in value:
                for found in ASSET_NAME.findall(value):
                    references.append((found, "name", trail))

    walk(data, "Content/Data/Blackwater.json")
    return references


def manifest_only_levels(root):
    """Chunk/DLC level packages registered in BlackwaterChunks.json but not authored yet.

    native/README.md: chunk streaming is manifest-only and chunk sublevels are not
    yet authored or wired up. Only levelPackage/package registrations count, and
    only when the manifest still says streamingStatus == "manifest-only".
    """
    manifest_path = ROOT / "Content" / "Data" / "BlackwaterChunks.json"
    if not manifest_path.exists():
        return set()
    manifest = json.loads(read(manifest_path))
    if manifest.get("streamingStatus") != "manifest-only":
        return set()
    levels = set()
    rules = manifest.get("packageRules", {})
    roots = [rules.get("baseRoot", ""), rules.get("dlcRoot", "")]
    for chunk in manifest.get("chunks", []):
        levels.add(chunk.get("levelPackage", ""))
    for dlc in manifest.get("dlcs", []):
        roots += [dlc.get("packageRoot", ""), dlc.get("mapPackageRoot", "")]
    # Automation tests may name a hypothetical DLC chunk under a registered DLC root.
    levels.discard("")
    return levels, [r for r in roots if r]


def is_manifest_only_level(package, root):
    levels, roots = manifest_only_levels(root)
    return package in levels or any(package.startswith(r) and len(package) > len(r) for r in roots)


def folder_for(name):
    if name.startswith("SM_"):
        return "Kit"
    if name.startswith("M_"):
        return "Materials"
    return "Characters"


def audit(references, produced, root):
    """Return human-readable problems; empty means every reference resolves."""
    problems = []
    names = {path.rsplit("/", 1)[1] for path in produced}
    for reference, kind, location in references:
        if kind == "unresolved":
            problems.append(reference + " (" + location + ")")
            continue
        if kind == "name":
            if reference not in names:
                problems.append(reference + " is not produced by the art naming (" + location + ")")
            continue
        package, _, obj = reference.partition(".")
        if obj and obj != package.rsplit("/", 1)[1]:
            problems.append(reference + " object name does not match its package (" + location + ")")
            continue
        if package in produced:
            continue
        if kind == "path" and is_manifest_only_level(package, root):
            continue  # registered chunk/DLC level, not authored yet (see module docstring)
        if kind == "path" and (reference == root or reference.endswith("/")) and (
                reference.rstrip("/") == root or any(p.startswith(reference) for p in produced)
                or reference.startswith(root + "/")):
            # A content folder or package root used for prefix checks, not one asset.
            # Roots below /Game/Nightfall are accepted as folders; a mistyped folder
            # that is loaded as an asset would not end in "/".
            continue
        problems.append(reference + " is not produced by the importer (" + location + ")")
    return sorted(set(problems))


class NativeAssetReferenceAuditTest(unittest.TestCase):
    def setUp(self):
        self.produced, self.manifest_rule, self.root = produced_assets()
        self.references = collect_references()

    def test_every_native_asset_reference_is_produced(self):
        problems = audit(self.references, self.produced, self.root)
        self.assertEqual(problems, [], "Native asset references with no matching art:\n" + "\n".join(problems))

    def test_audit_sees_literal_and_constructed_references(self):
        kinds = {kind for _, kind, _ in self.references}
        self.assertIn("path", kinds)
        self.assertIn("constructed", kinds)
        self.assertNotIn("unresolved", kinds)
        found = {reference for reference, _, _ in self.references}
        for expected in ("/Game/Nightfall/Characters/SK_Operative.SK_Operative",
                         "/Game/Nightfall/Kit/SM_StreetLamp",
                         "/Game/Nightfall/Materials/M_WarmWindows",
                         "/Game/Nightfall/Maps/Blackwater"):
            self.assertIn(expected, found)
        self.assertGreaterEqual(len(self.references), 30)

    def test_expected_names_follow_authoring_and_palette(self):
        for name in ("SM_Wreck", "SM_PulseCarbine", "SK_Infected", "AN_Death", "M_RoadMark"):
            self.assertIn(self.root + "/" + folder_for(name) + "/" + name, self.produced)
        if ART_MANIFEST.exists():
            manifest = json.loads(read(ART_MANIFEST))
            self.assertEqual(manifest.get("kit"), self.manifest_rule["kit"])
            self.assertEqual(manifest.get("clips"), self.manifest_rule["clips"])

    def test_audit_reports_misnamed_references(self):
        broken = self.references + [
            ("/Game/Nightfall/Kit/SM_PumpStationn.SM_PumpStationn", "path", "temporary"),
            ("/Game/Nightfall/Kit/SM_StreetLmap", "constructed", "temporary"),
            ("AN_Walkk", "name", "temporary"),
            ("/Game/Nightfall/Characters/AN_Walk.AN_Wlalk", "path", "temporary"),
        ]
        problems = "\n".join(audit(broken, self.produced, self.root))
        for missing in ("SM_PumpStationn", "SM_StreetLmap", "AN_Walkk", "AN_Wlalk"):
            self.assertIn(missing, problems)


if __name__ == "__main__":
    unittest.main()

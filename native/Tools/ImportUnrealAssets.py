"""Unreal Editor Python commandlet for the Blackwater map and its derived assets."""
import json
import os
from pathlib import Path

import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
INPUTS = Path(os.environ.get("NIGHTFALL_ART_ROOT", str(PROJECT / "Saved" / "BuildInputs")))
ASSETS = "/Game/Nightfall"
EDITOR = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
GRAPH = unreal.MaterialEditingLibrary


def import_asset(filename, folder, name, asset_class, options=None):
    package = folder + "/" + name
    if EDITOR.does_asset_exist(package):
        asset = EDITOR.load_asset(package)
        if not isinstance(asset, asset_class):
            raise RuntimeError(f"{package} is not a {asset_class.__name__}")
        return asset, False

    source = INPUTS / filename
    if not source.is_file():
        raise FileNotFoundError(source)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(source))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", False)
    task.set_editor_property("save", False)
    if options:
        task.set_editor_property("options", options)
    TOOLS.import_asset_tasks([task])
    asset = EDITOR.load_asset(package) if EDITOR.does_asset_exist(package) else None
    if asset is None:
        imported = task.get_editor_property("imported_object_paths")
        choices = [obj for path in imported if isinstance(obj := EDITOR.load_asset(path), asset_class)]
        if len(choices) != 1 or not EDITOR.rename_asset(choices[0].get_path_name(), package):
            raise RuntimeError(f"{filename} did not import as {asset_class.__name__}: {imported}")
        asset = EDITOR.load_asset(package)
    if not isinstance(asset, asset_class):
        raise RuntimeError(f"Unreal did not create {package}")
    return asset, True


def save(asset):
    if not EDITOR.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Failed saving {asset.get_path_name()}")


def fbx_options(kind, materials=False, skeleton=None):
    types = unreal.FBXImportType
    options = unreal.FbxImportUI()
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property("import_mesh", kind != types.FBXIT_ANIMATION)
    options.set_editor_property("import_as_skeletal", kind != types.FBXIT_STATIC_MESH)
    options.set_editor_property("import_animations", kind == types.FBXIT_ANIMATION)
    options.set_editor_property("import_materials", materials)
    options.set_editor_property("import_textures", materials)
    options.set_editor_property("mesh_type_to_import", kind)
    if skeleton:
        options.set_editor_property("skeleton", skeleton)
    return options


def scalar(material, value, prop, y):
    expression = GRAPH.create_material_expression(material, unreal.MaterialExpressionConstant, -490, y)
    expression.set_editor_property("r", value)
    if not GRAPH.connect_material_property(expression, "", prop):
        raise RuntimeError(f"Failed adding {prop} to {material.get_name()}")


def vector(material, values, prop, y):
    expression = GRAPH.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -490, y)
    expression.set_editor_property("constant", unreal.LinearColor(*values, 1))
    if not GRAPH.connect_material_property(expression, "", prop):
        raise RuntimeError(f"Failed adding {prop} to {material.get_name()}")


def textured_surface(material, palette):
    coordinates = GRAPH.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -925, -240)
    coordinates.set_editor_property("u_tiling", palette["repeat"])
    coordinates.set_editor_property("v_tiling", palette["repeat"])
    material_props = unreal.MaterialProperty
    types = unreal.MaterialSamplerType
    for layer, prop, sampler, output, y in (
        ("color", material_props.MP_BASE_COLOR, types.SAMPLERTYPE_COLOR, "RGB", -470),
        ("normal", material_props.MP_NORMAL, types.SAMPLERTYPE_NORMAL, "RGB", -220),
        ("rough", material_props.MP_ROUGHNESS, types.SAMPLERTYPE_MASKS, "R", 30),
    ):
        name = palette["texture"] + "-" + layer
        texture, created = import_asset(
            name + ".png", ASSETS + "/Textures", "TX_" + name.replace("-", "_"), unreal.Texture2D)
        if created and layer != "color":
            texture.set_editor_property("srgb", False)
            compression = unreal.TextureCompressionSettings
            texture.set_editor_property("compression_settings",
                compression.TC_NORMALMAP if layer == "normal" else compression.TC_MASKS)
            if layer == "normal":
                texture.set_editor_property("flip_green_channel", True)
        if created:
            save(texture)
        sample = GRAPH.create_material_expression(material, unreal.MaterialExpressionTextureSample, -600, y)
        sample.set_editor_property("texture", texture)
        sample.set_editor_property("sampler_type", sampler)
        if not GRAPH.connect_material_expressions(coordinates, "", sample, "Coordinates"):
            raise RuntimeError(f"Failed to connect texture coordinates for {name}")
        if not GRAPH.connect_material_property(sample, output, prop):
            raise RuntimeError(f"Failed to connect {layer} for {material.get_name()}")


def import_materials():
    models = {}
    palette = json.loads((PROJECT / "Tools" / "ArtPalette.json").read_text(encoding="utf-8"))
    props = unreal.MaterialProperty
    for name, values in palette.items():
        asset_name = "M_" + name
        directory = ASSETS + "/Materials"
        path = directory + "/" + asset_name
        if EDITOR.does_asset_exist(path):
            models[name] = EDITOR.load_asset(path)
            continue
        material = TOOLS.create_asset(asset_name, directory, unreal.Material, unreal.MaterialFactoryNew())
        if not material:
            raise RuntimeError(f"Failed creating {asset_name}")
        if "texture" in values:
            textured_surface(material, values)
        else:
            vector(material, values["color"], props.MP_BASE_COLOR, -190)
            scalar(material, values["roughness"], props.MP_ROUGHNESS, 30)
        scalar(material, values.get("metallic", 0.0), props.MP_METALLIC, 180)
        if power := values.get("emission", 0):
            vector(material, [color * power for color in values["color"]], props.MP_EMISSIVE_COLOR, 350)
        GRAPH.recompile_material(material)
        save(material)
        models[name] = material
    return models


def import_kit(manifest, materials):
    static_editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for name in manifest["kit"]:
        mesh, created = import_asset(name + ".fbx", ASSETS + "/Kit", name, unreal.StaticMesh,
            fbx_options(unreal.FBXImportType.FBXIT_STATIC_MESH, materials=True))
        if not created:
            continue
        if name != "SM_Wreck":
            for index, slot in enumerate(mesh.get_editor_property("static_materials")):
                imported_name = str(slot.get_editor_property("imported_material_slot_name"))
                target = materials.get(imported_name)
                if target:
                    mesh.set_material(index, target)
        if name in {"SM_Triage", "SM_PumpStation", "SM_SignalTower", "SM_ValveTank", "SM_Wreck"}:
            settings = static_editor.get_nanite_settings(mesh)
            settings.set_editor_property("enabled", True)
            static_editor.set_nanite_settings(mesh, settings, True)
        save(mesh)


def import_characters(manifest):
    folder = ASSETS + "/Characters"
    kind = unreal.FBXImportType
    soldier, created = import_asset("SK_Operative.fbx", folder, "SK_Operative", unreal.SkeletalMesh,
        fbx_options(kind.FBXIT_SKELETAL_MESH, materials=True))
    skeleton = soldier.get_editor_property("skeleton")
    if not skeleton:
        raise RuntimeError("The operative rig imported without a skeleton")
    if created:
        save(soldier)
        save(skeleton)
    infected, created = import_asset("SK_Infected.fbx", folder, "SK_Infected", unreal.SkeletalMesh,
        fbx_options(kind.FBXIT_SKELETAL_MESH, materials=True, skeleton=skeleton))
    if infected.get_editor_property("skeleton") != skeleton:
        raise RuntimeError("Infected and operative rigs must share the motion skeleton")
    if created:
        save(infected)
    for name in manifest["clips"]:
        animation, created = import_asset(name + ".fbx", folder, name, unreal.AnimSequence,
            fbx_options(kind.FBXIT_ANIMATION, skeleton=skeleton))
        if created:
            animation.set_editor_property("force_root_lock", True)
            save(animation)


def main():
    manifest = json.loads((INPUTS / "manifest.json").read_text(encoding="utf-8"))
    if manifest.get("schema") != 1:
        raise RuntimeError("Unsupported Blackwater art pack")
    materials = import_materials()
    import_kit(manifest, materials)
    import_characters(manifest)
    pulse, created = import_asset("Pulse.wav", ASSETS + "/Audio", "Pulse", unreal.SoundWave)
    if created:
        save(pulse)

    path = ASSETS + "/Maps/Blackwater"
    if not EDITOR.does_asset_exist(path):
        level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if not level.new_level(path, is_partitioned_world=True) or not level.save_current_level():
            raise RuntimeError("Unreal could not create the Blackwater level")
    for directory in ("Materials", "Textures", "Kit", "Characters", "Audio", "Maps"):
        EDITOR.save_directory(ASSETS + "/" + directory, only_if_is_dirty=True, recursive=True)
    unreal.log("NIGHTFALL_EDITOR_IMPORT_READY")


if __name__ == "__main__":
    main()

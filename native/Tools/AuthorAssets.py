"""Author the Nightfall kit and export editor-ready FBX, PNG and WAV inputs."""
import argparse
import json
import math
import random
import sys
import wave
from array import array
from pathlib import Path

import bpy
from mathutils import Vector

STYLE = json.loads(Path(__file__).with_name("ArtPalette.json").read_text(encoding="utf-8"))
MATERIALS = {}


def use_materials():
    MATERIALS.clear()
    for name, values in STYLE.items():
        material = bpy.data.materials.new(name)
        material.diffuse_color = (*values["color"], 1)
        material.use_nodes = True
        bsdf = material.node_tree.nodes.get("Principled BSDF")
        bsdf.inputs["Base Color"].default_value = material.diffuse_color
        bsdf.inputs["Roughness"].default_value = values["roughness"]
        bsdf.inputs["Metallic"].default_value = values.get("metallic", 0)
        bsdf.inputs["Emission Color"].default_value = material.diffuse_color
        bsdf.inputs["Emission Strength"].default_value = values.get("emission", 0)
        MATERIALS[name] = material


def finish(obj, name, material, bevel):
    obj.name = name
    obj.data.materials.append(MATERIALS[material])
    if bevel:
        beveler = obj.modifiers.new("Rounded machined edges", "BEVEL")
        beveler.width = bevel
        beveler.segments = 2
        bpy.ops.object.modifier_apply(modifier=beveler.name)
    return obj


def box(name, position, size, material, radius=.025):
    bpy.ops.mesh.primitive_cube_add(size=1, location=position)
    obj = bpy.context.object
    obj.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(obj, name, material, radius)


def pipe(name, start, end, radius, material):
    a, b = Vector(start), Vector(end)
    delta = b - a
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=radius, depth=delta.length, location=(a+b)/2)
    obj = bpy.context.object
    obj.rotation_euler = delta.to_track_quat("Z", "Y").to_euler()
    return finish(obj, name, material, min(.022, radius/5))


def beam(name, start, end, thickness, material):
    a, b = Vector(start), Vector(end)
    delta = b - a
    obj = box(name, (a+b)/2, (thickness, thickness, delta.length), material, thickness*.12)
    obj.rotation_euler = delta.to_track_quat("Z", "Y").to_euler()
    return obj


def triage():
    box("Slab", (0,0,.11), (9,7.4,.22), "Concrete")
    box("Back panel", (0,-3.53,1.62), (8.7,.17,3), "Paint")
    for x in (-4.34,4.34):
        box("Shelter side", (x,-.10,1.63), (.18,6.85,3), "Paint")
        for y in (-3.46,3.15):
            box("Frame", (x,y,2.0), (.24,.23,3.98), "Steel")
        box("Amber stripe", (x,-.06,2.6), (.195,6.92,.15), "Hazard")
    box("Roof", (0,-.09,3.92), (9.1,7.38,.24), "Steel")
    for i in range(23):
        box("Roof fold", (-4.25+i*.386,-.07,4.10), (.15,7.36,.12), "Paint")
    box("Fascia", (0,3.59,3.45), (8.72,.26,.65), "Ivory")
    for x in (-2.25,2.25):
        box("Worklight", (x,2.65,3.76), (2.03,.19,.11), "Lamp")
        box("Equipment bench", (x,-2.65,1.0), (2.9,1.06,.15), "Ivory")
        box("Bench frame", (x,-2.65,.56), (2.45,.94,.79), "Steel")


def tank():
    pipe("Footing", (0,0,0), (0,0,.18), 1.02, "Concrete")
    pipe("Lower flange", (0,0,.16), (0,0,.3), .86, "Steel")
    pipe("Pressure vessel", (0,0,.28), (0,0,2.85), .76, "Paint")
    pipe("Inspection flange", (0,0,2.73), (0,0,2.92), .84, "Hazard")
    pipe("Outlet", (0,0,2.88), (0,0,3.24), .24, "Rust")
    for i in range(10):
        angle = i*math.tau/10
        x,y = math.cos(angle)*.73, math.sin(angle)*.73
        pipe("Flange fastener", (x,y,2.91), (x,y,2.99), .045, "Steel")
    box("Gauge", (0,.765,1.93), (.32,.14,.42), "Steel")
    box("Gauge display", (0,.847,1.95), (.28,.04,.29), "Signal")


def pump():
    box("Floodworks foundation", (0,0,.13), (12.4,7.05,.26), "Concrete")
    box("Raised service deck", (0,1.2,.34), (12.1,4.42,.19), "Steel")
    for x in (-3.3,3.3):
        pipe("Pump barrel", (x,-.55,.97), (x,1.67,.97), .61, "Paint")
        for y in (-.61,1.63):
            pipe("Pump flange", (x,y-.08,.97), (x,y+.08,.97), .69, "Hazard")
        pipe("Motor", (x,-1.47,.97), (x,-.59,.97), .42, "Steel")
        pipe("Riser", (x,1.61,1.0), (x,1.61,2.28), .27, "Rust")
        for y in (-2.88,2.86):
            beam("Shed truss", (x*1.49,y,.25), (x*1.49,y,4.23), .20, "Steel")
    pipe("Return header", (-4.0,1.61,2.27), (4.0,1.61,2.27), .26, "Rust")
    for x in (-5.28,5.28):
        pipe("Return flank", (x,1.97,.46), (x,1.97,2.3), .22, "Steel")
        pipe("Upper coupling", (x,1.97,2.28), (x*.70,1.97,2.28), .22, "Rust")
    box("Canopy", (0,1.06,4.18), (12.37,4.86,.19), "Paint")
    for x in (-4.76,0,4.76):
        box("Worklight", (x,-1.23,4.06), (1.32,.20,.11), "Lamp")
        box("Warning stripe", (x,-3.02,.31), (.74,.14,.037), "Hazard")
    box("Shed fascia", (0,-1.43,3.87), (12.32,.19,.48), "Steel")


def tower():
    box("Tower base", (0,0,.2), (10.4,9.3,.4), "Concrete")
    for ix in (-1,1):
        for iy in (-1,1):
            foot=(ix*3.1,iy*3.1,.32)
            top=(ix*.88,iy*.88,19.9)
            beam("Mast leg", foot, top, .31, "Steel")
            for floor in range(5):
                z=.4+floor*3.9
                zb=z+3.9
                w=3.1-floor*.445
                wn=w-.445
                beam("Cross brace", (ix*w,iy*w,z), (-ix*wn,iy*wn,zb), .14, "Rust")
                beam("Cross brace", (ix*w,iy*w,z), (ix*wn,-iy*wn,zb), .14, "Steel")
            for z,w in ((4.3,2.65),(8.2,2.2),(12.1,1.76),(16,1.32),(19.9,.88)):
                beam("Floor frame", (ix*w,iy*w,z), (-ix*w,iy*w,z), .20, "Steel")
    box("Signal deck", (0,0,18.7), (3.4,3.15,.27), "Paint")
    pipe("Top aerial", (0,0,18.9), (0,0,22.58), .09, "Steel")
    box("Beacon", (0,0,22.62), (.3,.3,.3), "Lamp")
    for side in (-1,1):
        pipe("Maintenance rung rail", (side*.24,3,.5), (side*.24,.96,19.9), .055, "Hazard")
    for i in range(41):
        z=.6+i*.46
        y=3-(z/20)*2.04
        pipe("Maintenance rung", (-.24,y,z), (.24,y,z), .028, "Steel")


def terminal():
    box("Base", (0,0,.052), (1.3,.9,.104), "Steel")
    box("Chassis", (0,-.06,.58), (.82,.53,1.05), "Paint")
    box("Faceplate", (0,.22,.95), (1.08,.11,.55), "Steel")
    box("Scope", (0,.283,1.03), (.69,.035,.29), "Signal")
    for x in (-.37,-.22,-.07,.08,.23,.38):
        box("Input key", (x,.285,.78), (.09,.055,.083), "Ivory", .012)
    pipe("Antenna", (.39,-.21,1.05), (.39,-.21,1.35), .024, "Steel")


def evac():
    box("Pad slab", (0,0,.11), (8.12,8.12,.22), "Steel")
    for side in (-1,1):
        box("Painted rail", (side*3.46,0,.236), (.21,7.6,.022), "Hazard", .004)
        box("Painted pad mark", (side*.67,0,.236), (.25,2.68,.022), "Ivory", .004)
        for i in (-1,0,1):
            box("Pad edge light", (side*3.79,i*2.6,.31), (.25,.33,.22), "Signal")
    box("Painted pad mark", (0,0,.237), (1.64,.25,.023), "Ivory", .004)


def container():
    box("Cargo body", (0,0,1.25), (6,2.4,2.5), "Paint")
    for y in (-1.208,1.208):
        for i in range(22):
            box("Cargo rib", (-2.82+i*.264,y,1.26), (.078,.087,2.22), "Steel", .012)
    for x in (-2.961,2.961):
        for y in (-1.17,1.17):
            box("Corner column", (x,y,1.24), (.16,.16,2.52), "Rust")
    for y in (-.67,-.16,.16,.67):
        pipe("Door lock", (3.046,y,.27), (3.046,y,2.29), .028, "Steel")


def barrier():
    box("Barrier foot", (0,0,.13), (4.67,1.18,.26), "Concrete")
    box("Barrier spine", (0,0,.54), (4.48,.67,.68), "Concrete", .15)
    box("Barrier top", (0,0,.95), (4.36,.48,.19), "Steel")
    for i in range(6):
        mark=box("Reflective plate", (-1.9+i*.74,.354,.61), (.27,.022,.48), "Hazard", .006)
        mark.rotation_euler[1]=.38


def street_lamp():
    pipe("Lamp standard", (0,0,0), (0,0,6), .105, "Steel")
    beam("Curved standard", (0,0,5.6), (1.62,0,6.1), .14, "Steel")
    box("Lamp shade", (1.68,0,6.13), (.72,.43,.22), "Steel")
    box("Diffuser", (1.68,0,5.992), (.62,.34,.064), "Lamp")
    pipe("Pedestal", (0,0,0), (0,0,.50), .19, "Rust")


def supply_locker():
    box("Locker shell", (0,0,.65), (1.74,.8,1.30), "Paint")
    box("Locker face", (0,.414,.72), (1.6,.08,1.12), "Steel")
    for x in (-.64,.64):
        box("Protective upright", (x,.466,.71), (.18,.07,1.23), "Hazard")
    box("Status panel", (0,.467,1.03), (.48,.036,.16), "Ivory")
    pipe("Handle", (-.21,.54,.64), (.21,.54,.64), .038, "Steel")


def carbine():
    box("Receiver", (.09,0,.062), (.45,.086,.137), "Steel", .018)
    box("Battery casing", (.11,0,-.05), (.19,.087,.084), "Paint", .015)
    box("Butt plate", (-.184,0,.051), (.19,.063,.12), "Grip", .016)
    box("Fore grip", (.302,0,.04), (.19,.096,.10), "Paint", .02)
    for y in (-.052,.052):
        box("Cell status", (.147,y,.059), (.124,.011,.013), "Signal", .005)
    pipe("Emitter barrel", (.307,0,.061), (.519,0,.061), .032, "Steel")
    pipe("Emitter shroud", (.473,0,.061), (.556,0,.061), .048, "Grip")
    box("Rail", (.113,0,.14), (.31,.057,.027), "Rust", .008)
    box("Grip", (-.062,0,-.039), (.095,.061,.115), "Grip", .021)


KIT = {
    "Triage": triage, "PumpStation": pump, "SignalTower": tower, "SurveyTerminal": terminal,
    "EvacPad": evac, "Container": container, "ValveTank": tank, "Barrier": barrier,
    "StreetLamp": street_lamp, "SupplyLocker": supply_locker, "PulseCarbine": carbine,
}

CLIPS = {
    "AN_Idle": "ready_idle", "AN_Walk": "ready_walk", "AN_Run": "ready_sprint",
    "AN_Aim": "aim_idle", "AN_Reload": "reload", "AN_Down": "downed",
    "AN_InfectedIdle": "idle", "AN_InfectedRun": "run", "AN_Melee": "melee", "AN_Death": "death",
}


def fresh_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0
    scene.render.fps = 24
    return scene


def select(objects):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]


def export_fbx(path, objects, animation=False):
    select(objects)
    bpy.ops.export_scene.fbx(
        filepath=str(path), use_selection=True, object_types={"ARMATURE","MESH"},
        use_mesh_modifiers=True, mesh_smooth_type="FACE", add_leaf_bones=False,
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
        path_mode="COPY", embed_textures=True, bake_anim=animation,
        bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
        bake_anim_simplify_factor=0.0,
    )


def export_kit(output, source):
    for name, author in KIT.items():
        fresh_scene()
        use_materials()
        author()
        objects = [obj for obj in bpy.context.scene.objects if obj.type=="MESH"]
        select(objects)
        bpy.ops.object.join()
        bpy.context.object.name = "SM_" + name
        export_fbx(output / ("SM_" + name + ".fbx"), [bpy.context.object])
    fresh_scene()
    bpy.ops.import_scene.gltf(filepath=str(source / "models" / "burnt-car.glb"))
    objects = [obj for obj in bpy.context.scene.objects if obj.type=="MESH"]
    select(objects)
    for obj in objects:
        transform = obj.matrix_world.copy()
        obj.parent = None
        obj.matrix_world = transform
    bpy.ops.object.join()
    bpy.context.object.name="SM_Wreck"
    export_fbx(output / "SM_Wreck.fbx", [bpy.context.object])


def export_characters(output, source):
    scene = fresh_scene()
    bpy.ops.import_scene.gltf(filepath=str(source / "models" / "soldier.glb"))
    rig = next(obj for obj in scene.objects if obj.type=="ARMATURE")
    body = next(obj for obj in scene.objects if obj.type=="MESH" and any(mod.type=="ARMATURE" for mod in obj.modifiers))
    data = rig.animation_data
    for track in data.nla_tracks:
        track.mute=True
    data.action=None
    for bone in rig.pose.bones:
        bone.matrix_basis.identity()
    bpy.context.view_layer.update()
    export_fbx(output / "SK_Operative.fbx", [rig,body])
    for target, motion in CLIPS.items():
        def matches(name):
            return name == motion or name.startswith(motion + "_Bamen")

        candidates = {}
        for track in data.nla_tracks:
            for strip in track.strips:
                imported = strip.action
                if imported is None:
                    continue
                if any(matches(name) for name in
                       (track.name, strip.name, imported.name)):
                    slot = getattr(strip, "action_slot", None)
                    key = (imported.name, getattr(slot, "identifier", ""))
                    candidates[key] = (imported, slot)

        if not candidates:
            for imported in bpy.data.actions:
                if matches(imported.name):
                    slots = list(getattr(imported, "slots", ()))
                    if len(slots) > 1:
                        raise RuntimeError(
                            f"Ambiguous animation slots: {imported.name}")
                    candidates[(imported.name, "")] = (
                        imported, slots[0] if slots else None)

        if len(candidates) != 1:
            raise RuntimeError(
                f"Cannot uniquely resolve {motion}; "
                f"candidates={list(candidates)}; "
                f"actions={[a.name for a in bpy.data.actions]}")

        action, slot = next(iter(candidates.values()))
        print(f"ANIMATION MAPPED: {motion} -> {action.name}")
        data.action = action
        if slot is not None:
            data.action_slot = slot
        scene.frame_start=math.floor(action.frame_range[0])
        scene.frame_end=math.ceil(action.frame_range[1])
        scene.frame_set(scene.frame_start)
        export_fbx(output / (target+".fbx"), [rig], animation=True)
    data.action=None
    for bone in rig.pose.bones:
        bone.matrix_basis.identity()
    for index, material in enumerate(body.data.materials):
        changed = material.copy()
        changed.name = "Infected_" + material.name
        body.data.materials[index] = changed
        if not changed.use_nodes:
            continue
        shader = next((node for node in changed.node_tree.nodes if node.type=="BSDF_PRINCIPLED"), None)
        if shader:
            socket = shader.inputs["Base Color"]
            for link in list(socket.links):
                changed.node_tree.links.remove(link)
            flesh = "flesh" in material.name.lower() or "skin" in material.name.lower()
            socket.default_value = (.31,.36,.29,1) if flesh else (.15,.17,.145,1)
            shader.inputs["Roughness"].default_value = .87
    bpy.context.view_layer.update()
    export_fbx(output / "SK_Infected.fbx", [rig,body])


def export_pulse(output):
    rng = random.Random(479)
    rate = 48000
    samples = array("h")
    for i in range(round(rate*.31)):
        t=i/rate
        envelope=min(t*900,1)*math.exp(-t*18)
        tone=.60*math.sin(math.tau*(146*t+91*(1-math.exp(-t*30))/30))
        hiss=.23*rng.uniform(-1,1)*math.exp(-t*19)
        ring=.18*math.sin(math.tau*530*t)*math.exp(-t*14)
        samples.append(round(max(-1,min(1,(tone+hiss+ring)*envelope)) * 29000))
    if sys.byteorder!="little":
        samples.byteswap()
    with wave.open(str(output / "Pulse.wav"), "wb") as file:
        file.setparams((1,2,rate,0,"NONE","not compressed"))
        file.writeframes(samples.tobytes())


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    source=args.source.resolve()
    output=args.output.resolve()
    output.mkdir(parents=True,exist_ok=True)
    export_kit(output, source)
    export_characters(output, source)
    export_pulse(output)
    manifest={"schema":1,"kit":["SM_"+name for name in KIT]+["SM_Wreck"],"clips":list(CLIPS)}
    (output/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n",encoding="utf-8")
    print("NIGHTFALL_ART_READY", output)


if __name__=="__main__":
    main()

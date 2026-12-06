"""Render a Blender art review of the same kit exported to Unreal."""
import argparse
import math
import sys
from pathlib import Path

import bpy
from mathutils import Euler, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from AuthorAssets import MATERIALS, STYLE, box, fresh_scene, use_materials


def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--inputs", type=Path, required=True)
    cli.add_argument("--output", type=Path, required=True)
    args=cli.parse_args(sys.argv[sys.argv.index("--")+1:])
    scene=fresh_scene()
    use_materials()
    coordinates = bpy.data.objects.new("World texture origin", None)
    scene.collection.objects.link(coordinates)
    for name, values in STYLE.items():
        if "texture" not in values:
            continue
        tree = MATERIALS[name].node_tree
        bsdf = tree.nodes.get("Principled BSDF")
        coord = tree.nodes.new("ShaderNodeTexCoord")
        coord.object = coordinates
        transform = tree.nodes.new("ShaderNodeVectorMath")
        transform.operation = "SCALE"
        transform.inputs["Scale"].default_value = .63 if name == "Brick" else .48
        tree.links.new(coord.outputs["Object"],transform.inputs[0])
        for layer, target in (("color","Base Color"),("rough","Roughness")):
            node = tree.nodes.new("ShaderNodeTexImage")
            node.image = bpy.data.images.load(
                str(args.inputs / (values["texture"]+"-"+layer+".png")),check_existing=True)
            node.projection = "BOX"
            node.projection_blend = .15
            tree.links.new(transform.outputs["Vector"],node.inputs["Vector"])
            tree.links.new(node.outputs["Color"],bsdf.inputs[target])
            if layer == "rough":
                node.image.colorspace_settings.name="Non-Color"
                bump=tree.nodes.new("ShaderNodeBump")
                bump.inputs["Distance"].default_value=.027
                bump.inputs["Strength"].default_value=.32
                tree.links.new(node.outputs["Color"],bump.inputs["Height"])
                tree.links.new(bump.outputs["Normal"],bsdf.inputs["Normal"])

    def assembly(name, place, angle=0):
        before=set(scene.objects)
        bpy.ops.import_scene.fbx(filepath=str(args.inputs / ("SM_"+name+".fbx")))
        created=[obj for obj in scene.objects if obj not in before]
        meshes=[obj for obj in created if obj.type=="MESH"]
        points=[obj.matrix_world @ Vector(vertex) for obj in meshes for vertex in obj.bound_box]
        center=Vector(((max(v.x for v in points)+min(v.x for v in points))/2,
                       (max(v.y for v in points)+min(v.y for v in points))/2,
                       min(v.z for v in points)))
        orientation=math.radians(angle)
        rotation=Euler((0,0,orientation)).to_matrix()
        for obj in created:
            if obj.parent not in created:
                obj.location-=center
                obj.location.rotate(rotation)
                obj.location+=Vector(place)
                obj.rotation_euler[2]+=orientation
        for mesh in meshes:
            for slot in mesh.material_slots:
                key=slot.material.name.split(".")[0] if slot.material else ""
                if key in STYLE:
                    slot.material=MATERIALS[key]

    box("Wet industrial street", (0,0,-.18),(61,44,.35),"Asphalt")
    box("Flood channel", (2,9,-.015),(53,5.9,.08),"Water")
    box("Retaining wall", (2,7.1,.34),(53,.36,.66),"Concrete")
    for i in range(14):
        box("Worn road marking",(-11+i*2.3,-3.9,.008),(1.2,.08,.022),"RoadMark",.005)
    assembly("PumpStation",(1,2.6,0),180)
    assembly("SurveyTerminal",(1,-1.35,0),180)
    assembly("SignalTower",(12,13,0),0)
    assembly("Triage",(-15,9,0),180)
    assembly("Barrier",(-7.8,-1,0),27)
    assembly("Container",(15,7.8,0),-9)
    assembly("Wreck",(-10.8,-6,0),32)
    for x,y in [(-8,2),(7,2),(19,10),(-16,7)]:
        assembly("StreetLamp",(x,y,0),-90)
    for i in range(10):
        x=-31+i*6.5
        h=7.8+(i*3%5)*1.4
        box("Warehouse shell",(x,17,h/2),(6.2,4.8,h),"Brick")
        box("Concrete cornice",(x,16,h+.11),(6.35,4.9,.22),"Concrete")
        for floor in range(3):
            for bay in range(4):
                wx=x-2.20+bay*1.42
                z=1.8+floor*2.1
                box("Window frame",(wx,14.49,z),(1.02,.11,1.35),"Steel")
                box("Window glass",(wx,14.395,z),(.85,.08,1.17),
                    "WarmWindows" if (i*5+floor*3+bay)%11==0 else "Windows")

    def light(name, place, energy, rgb, size):
        data=bpy.data.lights.new(name,"AREA")
        data.energy=energy
        data.color=rgb
        data.shape="DISK"
        data.size=size
        obj=bpy.data.objects.new(name,data)
        scene.collection.objects.link(obj)
        obj.location=place
        obj.rotation_euler=(Vector((1,2,1))-obj.location).to_track_quat("-Z","Y").to_euler()

    light("Cold sky rim", (9,7,14), 4000,(.24,.49,1),11)
    light("Sodium street", (-8,-1,7), 2600,(1,.54,.24),5)
    light("Pump shed practical", (4,-.6,5.8), 1450,(.45,.8,.74),4)
    light("Foreground bounce", (-5,-8,6), 1700,(.64,.72,1),8)
    light("Rail tower backlight", (16,17,10), 3200,(.47,.61,1),8)

    scene.world=bpy.data.worlds.new("Blackwater night")
    scene.world.use_nodes=True
    scene.world.node_tree.nodes["Background"].inputs["Color"].default_value=(.05,.09,.18,1)
    scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value=.29
    bpy.ops.object.camera_add(location=(-14,-21,3.9))
    camera=bpy.context.object
    camera.rotation_euler=(Vector((2.9,6,6.2))-camera.location).to_track_quat("-Z","Y").to_euler()
    camera.data.lens=29
    scene.camera=camera
    scene.render.engine="CYCLES"
    scene.cycles.samples=64
    scene.cycles.use_denoising=False
    scene.render.resolution_x=1260
    scene.render.resolution_y=805
    scene.render.resolution_percentage=100
    scene.render.image_settings.file_format="JPEG"
    scene.render.image_settings.quality=92
    scene.render.filepath=str(args.output.resolve())
    scene.use_nodes=True
    compositor=scene.node_tree
    source=compositor.nodes.get("Render Layers")
    result=compositor.nodes.get("Composite")
    glow=compositor.nodes.new("CompositorNodeGlare")
    glow.glare_type="FOG_GLOW"
    glow.quality="HIGH"
    compositor.links.new(source.outputs["Image"],glow.inputs["Image"])
    compositor.links.new(glow.outputs["Image"],result.inputs["Image"])
    bpy.ops.render.render(write_still=True)


if __name__=="__main__":
    main()

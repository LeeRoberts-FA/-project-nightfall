"""Interactive Blender preview of the reviewed Blackwater district."""

import argparse
import fcntl
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import sys
import time

import bpy
from mathutils import Euler, Quaternion, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from AuthorAssets import MATERIALS, STYLE, fresh_scene, use_materials

BASE = "647eda3bb5ea5170f6eed4455bbaa40c467b5ae5"
DISTRICT = "native/Content/Data/Blackwater.json"
DETAIL = "native/Content/Data/BlackwaterPreview.json"
ASSETS = {
    "Triage", "PumpStation", "SignalTower", "StreetLamp", "SurveyTerminal", "SupplyLocker",
    "EvacPad", "ValveTank", "Container", "Wreck", "Barrier", "Operative", "Infected",
}
CHARACTERS = {"Operative", "Infected"}
SITE_IDS = ("triage", "pump", "relay")
SHADES = {"amber": (1, .50, .16), "blue": (.22, .47, 1), "green": (.15, 1, .65)}
EVENT = struct.Struct("=IhBB")
ABS_STICKS = (0, 1, 3, 4)
JSIOCGAXMAP = 0x80406A32


def git(project, *args):
    return subprocess.check_output(
        ["git", "--no-optional-locks", "-C", str(project), *args], timeout=3,
    )


def read_blob(project, commit, path):
    blob = f"{commit}:{path}"
    size = int(git(project, "cat-file", "-s", blob))
    if not 0 < size <= 65536:
        raise ValueError(f"{path} is outside the preview data limit")
    return json.loads(git(project, "show", blob))


def vector(value, low, high):
    if not isinstance(value, list) or len(value) != 3:
        raise ValueError("Expected three coordinates")
    if any(type(item) not in (int, float) or not lo <= item <= hi
           for item, lo, hi in zip(value, low, high)):
        raise ValueError("Coordinates outside preview limits")
    return Vector(value)


def location(value):
    return vector(value, (-135, -73, -2), (135, 73, 30))


def meters(value):
    return vector(value, (-13500, -7300, -200), (13500, 7300, 3000)) * .01


MAX_DETAIL = 192


def validate(district, details):
    if district["schema"] != 1 or district["id"] != "blackwater-signal":
        raise ValueError("Unexpected district schema")
    if district["units"] != "cm" or district["bounds"] != [27000, 14600]:
        raise ValueError("Preview must stay inside the approved first district")
    if [site["id"] for site in district["sites"]] != list(SITE_IDS):
        raise ValueError("Unexpected survey site IDs")
    if len(district["caches"]) != 2 or len(district["patrols"]) > 24:
        raise ValueError("Unexpected cache or patrol count")
    meters(district["spawn"])
    for site in (*district["sites"], *district["caches"], district["extraction"], *district["patrols"]):
        meters(site["location"])
    if details["schema"] != 1 or not isinstance(details["placements"], list) or len(details["placements"]) > MAX_DETAIL:
        raise ValueError("Preview detail changes exceed the supported schema")
    for item in details["placements"]:
        location(item["location"])
        kind = item["kind"]
        if kind == "model":
            if item["asset"] not in ASSETS or not -360 <= item.get("yaw", 0) <= 360:
                raise ValueError("Unsupported asset or yaw")
        elif kind == "surface":
            vector(item["size"], (.02, .02, .02), (90, 55, 20))
            if item["material"] not in MATERIALS:
                raise ValueError("Unknown surface material")
        elif kind == "light":
            if item["shade"] not in SHADES or not 0 < item["watts"] <= 5000:
                raise ValueError("Light outside preview limits")
        else:
            raise ValueError("Unknown placement type")


class ScenePreview:
    def __init__(self, args):
        self.args = args
        self.scene = bpy.context.scene if args.prepared else fresh_scene()
        self.scene.unit_settings.system = "METRIC"
        self.sources = {}
        self.cubes = {}
        self.layout = None
        self.commit = ""
        self.checked = ""
        self.verify_base()
        if args.prepared:
            self.commit = self.scene["nightfall_preview_revision"]
            self.checked = self.commit
            self.layout = self.scene.collection.children[self.scene["nightfall_preview_layout"]]
            self.sources = {name: bpy.data.collections[f"Nightfall art · {name}"] for name in ASSETS}
            MATERIALS.clear()
            MATERIALS.update({name: bpy.data.materials[name] for name in STYLE})
            self.cubes = {name: mesh for name in STYLE
                          if (mesh := bpy.data.meshes.get(f"Nightfall cube · {name}")) is not None}
            self.report_ready()
        else:
            use_materials()
            for material in MATERIALS.values():
                material.use_fake_user = True
            self.scene.world = bpy.data.worlds.new("Blackwater sky")
            self.scene.world.color = (.12, .16, .23)
            for name in sorted(ASSETS):
                self.asset(name)

    def verify_base(self):
        subprocess.run(
            ["git", "-C", str(self.args.project), "cat-file", "-e", f"{BASE}^{{commit}}"],
            check=True, timeout=3,
        )

    def asset(self, name):
        if name not in self.sources:
            filename = f"{'SK' if name in CHARACTERS else 'SM'}_{name}.fbx"
            before = set(bpy.data.objects)
            result = bpy.ops.import_scene.fbx(
                filepath=str(self.args.inputs / filename), use_anim=False,
                use_custom_props=False, use_image_search=False,
            )
            imported = list(set(bpy.data.objects) - before)
            meshes = [obj for obj in imported if obj.type == "MESH"]
            if result != {"FINISHED"} or not meshes:
                raise ValueError(f"Verified asset failed to import: {filename}")
            points = [obj.matrix_world @ Vector(point) for obj in meshes for point in obj.bound_box]
            origin = Vector((
                (min(v.x for v in points) + max(v.x for v in points)) * .5,
                (min(v.y for v in points) + max(v.y for v in points)) * .5,
                min(v.z for v in points),
            ))
            source = bpy.data.collections.new(f"Nightfall art · {name}")
            source.use_fake_user = True
            source.instance_offset = origin
            for obj in imported:
                source.objects.link(obj)
                for collection in list(obj.users_collection):
                    if collection != source:
                        collection.objects.unlink(obj)
            self.sources[name] = source
        return self.sources[name]

    def model(self, collection, asset, pos, yaw=0):
        obj = bpy.data.objects.new(asset, None)
        collection.objects.link(obj)
        obj.instance_type = "COLLECTION"
        obj.instance_collection = self.asset(asset)
        obj.empty_display_size = .3
        obj.location = pos
        obj.rotation_euler.z = math.radians(yaw)

    def box(self, collection, name, pos, size, material):
        if material not in self.cubes:
            mesh = bpy.data.meshes.new(f"Nightfall cube · {material}")
            mesh.from_pydata(
                [(-.5,-.5,-.5), (.5,-.5,-.5), (.5,.5,-.5), (-.5,.5,-.5),
                 (-.5,-.5,.5), (.5,-.5,.5), (.5,.5,.5), (-.5,.5,.5)],
                [], [(0,3,2,1), (4,5,6,7), (0,1,5,4), (1,2,6,5), (2,3,7,6), (3,0,4,7)],
            )
            mesh.materials.append(MATERIALS[material])
            self.cubes[material] = mesh
        obj = bpy.data.objects.new(name, self.cubes[material])
        collection.objects.link(obj)
        obj.location = pos
        obj.scale = size

    def light(self, collection, name, pos, shade, watts, kind="POINT"):
        data = bpy.data.lights.new(name, kind)
        data.color = SHADES[shade]
        data.energy = watts
        if kind == "POINT":
            data.shadow_soft_size = .7
        obj = bpy.data.objects.new(name, data)
        collection.objects.link(obj)
        obj.location = pos
        return obj

    def build(self, stage, district, details):
        ground = self.box
        ground(stage, "Industrial terrain", (0, 0, -.65), (270, 146, 1.3), "Asphalt")
        for index in range(35):
            ground(stage, "Road lane marking", (-123 + index * 7.2, -2.2, .01), (3.7, .22, .02), "RoadMark")
        for side in (-1, 1):
            ground(stage, "Perimeter wall", (0, side * 71.95, 1.7), (270, 2.1, 3.4), "Concrete")
            ground(stage, "Factory facade", (28.5, side * 52.7, 4.35), (64.8, 9.8, 8.7), "Concrete")
            for index in range(7):
                x, y = -122 + index * 18, side * 59.6
                height = 8.3 + (index * 19 % 5) * 1.64
                ground(stage, "Quarantine warehouse", (x, y, height/2), (16.8, 14.1, height), "Brick")
                ground(stage, "Warehouse cornice", (x, y, height+.2), (17.55, 14.73, .4), "Concrete")
                for floor in range(int(height / 2.22) - 1):
                    for bay in range(5):
                        color = "WarmWindows" if (index * 5 + floor * 3 + bay) % 11 == 0 else "Windows"
                        ground(stage, "Factory window", (x-6.8+bay*3.4, y-side*7.4, 3.5+floor*2.15),
                               (1.67, .14, 1.24), color)
                if index % 2 == 0:
                    self.model(stage, "StreetLamp", (x - 5.1, side * 45.7, 0), side * 90)
                    self.light(stage, "Quarantine lamp", (x - 5.1, side * 44, 5.7), "amber", 600)
        ground(stage, "Floodwater", (32.5, -57.65, .04), (71.8, 7.02, .08), "Water")
        ground(stage, "Retaining wall", (32.4, -53.8, .76), (72.4, 1.25, 1.52), "Concrete")
        ground(stage, "Pump approach", (27.9, 35.5, .14), (53, 35.4, .28), "Concrete")
        for index in range(6):
            self.model(stage, "ValveTank", (6.9 + index * 8.45, 56.8, 0), index * 19)
        for y in (-49.5, -40.6):
            ground(stage, "Rail bed", (91.95, y, .06), (78.1, 2.63, .12), "Rust")
            for gauge in (-.72, .72):
                ground(stage, "Steel rail", (91.95, y+gauge, .19), (78.1, .15, .21), "Steel")
            for index in range(94):
                ground(stage, "Rail sleeper", (52.9 + index * .83, y, .12), (.25, 2.06, .17), "Concrete")
        for x, y in ((80.3, -63.5), (92.6, -63.5), (119, -50.7), (50.9, 61.1)):
            self.model(stage, "Container", (x, y, 0))
        for x, y in ((-95.1, -15.3), (-23.4, 12.7), (48, -37.2)):
            self.model(stage, "Wreck", (x, y, 0), 18)
        for site, asset, offset in zip(district["sites"], ("Triage", "PumpStation", "SignalTower"),
                                       ((0,-1.74,-.2), (0,4.95,.09), (0,-4.05,-.2))):
            point = meters(site["location"])
            self.model(stage, asset, point + Vector(offset))
            self.model(stage, "SurveyTerminal", point + Vector((0, 0, -.11)), 90)
            self.light(stage, site["id"] + " signal", point + Vector((0, 0, 2.5)), "amber", 950)
        for item in district["caches"]:
            self.model(stage, "SupplyLocker", meters(item["location"]) + Vector((0, 0, -.2)), 90)
        self.model(stage, "EvacPad", meters(district["extraction"]["location"]))
        self.model(stage, "Operative", meters(district["spawn"]), 90)
        for index, patrol in enumerate(district["patrols"]):
            self.model(stage, "Infected", meters(patrol["location"]), (index * 47) % 360)
        moon = self.light(stage, "Nightfall moon", (0, 0, 70), "blue", 2.0, "SUN")
        moon.rotation_euler = Euler((.42, -.45, -.6))
        for item in details["placements"]:
            pos = location(item["location"])
            if item["kind"] == "model":
                self.model(stage, item["asset"], pos, item.get("yaw", 0))
            elif item["kind"] == "surface":
                ground(stage, "Reviewed surface", pos, item["size"], item["material"])
            else:
                self.light(stage, "Reviewed light", pos, item["shade"], item["watts"])

    @staticmethod
    def remove_layout(collection):
        for obj in list(collection.objects):
            light = obj.data if obj.type == "LIGHT" else None
            bpy.data.objects.remove(obj, do_unlink=True)
            if light and not light.users:
                bpy.data.lights.remove(light)
        bpy.data.collections.remove(collection)

    def refresh(self):
        revision = git(self.args.project, "rev-parse", "--verify", f"{self.args.ref}^{{commit}}").decode().strip()
        if revision == self.checked:
            return
        self.checked = revision
        git(self.args.project, "merge-base", "--is-ancestor", BASE, revision)
        district = read_blob(self.args.project, revision, DISTRICT)
        details = read_blob(self.args.project, revision, DETAIL)
        validate(district, details)
        stage = bpy.data.collections.new(f"BLACKWATER · {revision[:10]}")
        self.scene.collection.children.link(stage)
        try:
            self.build(stage, district, details)
        except Exception:
            self.remove_layout(stage)
            raise
        old = self.layout
        self.layout, self.commit = stage, revision
        if old:
            self.remove_layout(old)
        self.scene.name = f"Blackwater development · {revision[:10]}"
        self.scene["nightfall_preview_revision"] = revision
        self.scene["nightfall_preview_layout"] = stage.name
        self.report_ready()

    def report_ready(self):
        print(f"NIGHTFALL_PREVIEW_READY sha={self.commit} objects={len(self.layout.objects)} "
              f"verified_asset_types={len(self.sources)}", flush=True)

    def refresh_timer(self):
        try:
            self.refresh()
        except (KeyError, TypeError, ValueError, OSError, RuntimeError, subprocess.SubprocessError) as error:
            print(f"NIGHTFALL_PREVIEW_REJECTED {type(error).__name__}: {error}", flush=True)
        return 3.0


def viewports():
    for window in bpy.context.window_manager.windows:
        for area in window.screen.areas:
            if area.type == "VIEW_3D":
                yield area, area.spaces.active


class DualSense:
    def __init__(self, device):
        self.device = device
        self.fd = None
        self.axes = None
        self.values = {}
        self.armed = False
        self.last = time.monotonic()
        self.retry = 0.

    def poll(self):
        now = time.monotonic()
        dt = min(now - self.last, .1)
        self.last = now
        try:
            if self.fd is None:
                if now < self.retry:
                    return 0.15
                self.fd = os.open(self.device, os.O_RDONLY | os.O_NONBLOCK)
                codes = bytearray(64)
                fcntl.ioctl(self.fd, JSIOCGAXMAP, codes, True)
                self.axes = tuple(codes.index(axis) for axis in ABS_STICKS)
                print(f"NIGHTFALL_DUALSENSE_READY axes={self.axes}", flush=True)
            for _ in range(64):
                try:
                    packet = os.read(self.fd, EVENT.size)
                except BlockingIOError:
                    break
                if len(packet) != EVENT.size:
                    raise OSError("Joystick disconnected")
                _, value, kind, number = EVENT.unpack(packet)
                if kind & 0x7f == 2:
                    self.values[number] = max(-1., value / 32767)
        except (OSError, ValueError):
            if self.fd is not None:
                os.close(self.fd)
                self.fd = None
            self.values.clear()
            self.armed = False
            self.retry = now + 1.5
            return .15

        if not all(index in self.values for index in self.axes):
            return .04
        axes = tuple(self.values[index] for index in self.axes)
        if not self.armed:
            self.armed = all(abs(value) <= .16 for value in axes)
            return .04
        lx, ly, rx, ry = (0. if abs(value) <= .16 else value for value in axes)
        if not any((lx, ly, rx, ry)):
            return .04
        for area, space in viewports():
            view = space.region_3d
            if view.view_perspective != "PERSP":
                continue
            direction = view.view_rotation @ Vector((0, 0, -1))
            forward = Vector((direction.x, direction.y, 0))
            if forward.length_squared > .0001:
                forward.normalize()
                right = forward.cross(Vector((0, 0, 1)))
                view.view_location += (lx * right - ly * forward) * dt * 24
            yaw = Quaternion((0, 0, 1), -rx * dt * 1.8) @ view.view_rotation
            pitch = yaw @ Quaternion((1, 0, 0), -ry * dt * 1.2)
            view.view_rotation = pitch if abs((pitch @ Vector((0, 0, -1))).z) < .98 else yaw
            area.tag_redraw()
        return .04


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, required=True)
    parser.add_argument("--inputs", type=Path, required=True)
    parser.add_argument("--ref", default="refs/heads/feature/nightfall-30-live-preview")
    parser.add_argument("--joystick", type=Path)
    parser.add_argument("--save", type=Path)
    parser.add_argument("--prepared", action="store_true", help="reuse the opened preview blend")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    if not args.ref.startswith("refs/heads/feature/nightfall-30-"):
        parser.error("Use a reviewed Nightfall issue #30 development branch")
    if not bpy.app.background and not args.prepared:
        parser.error("Build the preview in background mode and open it with --prepared")
    preview = ScenePreview(args)
    preview.refresh()
    for _, space in viewports():
        space.clip_end = 600
        space.overlay.show_overlays = False
        space.shading.type = "SOLID"
        space.shading.color_type = "MATERIAL"
        space.shading.show_cavity = True
        view = space.region_3d
        view.view_perspective = "PERSP"
        view.view_rotation = Euler((1.12, 0., -1.2)).to_quaternion()
        view.view_location = (-22, 4, 6)
        view.view_distance = 112
    if args.save:
        bpy.ops.wm.save_as_mainfile(filepath=str(args.save))
    if not bpy.app.background:
        bpy.app.timers.register(preview.refresh_timer, first_interval=3)
        if args.joystick:
            bpy.app.timers.register(DualSense(args.joystick).poll, first_interval=.2)


if __name__ == "__main__":
    main()

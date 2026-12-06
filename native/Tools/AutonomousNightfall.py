"""Bounded autonomous Blackwater art production. No model-generated code execution."""
import argparse
import fcntl
import getpass
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request

HOME = Path("/var/lib/lxrion")
REPO = HOME / "projects/nightfall"
BASE = HOME / "models/development/nightfall"
INPUTS = REPO / "native/Saved/BuildInputs"
DETAIL = "native/Content/Data/BlackwaterPreview.json"
DISTRICT = "native/Content/Data/Blackwater.json"
MAX_DETAIL = 128
CAP = 6
DOORS = ("Paint", "Rust", "Ivory", "Steel")
TRIM = ("Hazard", "Ivory", "Steel", "Rust")
SHADES = ("amber", "blue", "green")
SLOTS = [(-122,-1),(-104,-1),(-86,-1),(-68,-1),(-50,-1),(-32,-1),
         (-122,1),(-104,1),(-86,1),(-68,1),(-50,1),(-32,1)]


def git(*args, data=None, env=None):
    return subprocess.check_output(
        ["git", "-C", str(REPO), *args], input=data, env=env, timeout=30)


def head(ref):
    return git("rev-parse", "--verify", ref + "^{commit}").decode().strip()


def read(ref, path):
    return json.loads(git("show", ref + ":" + path))


def put(path, data):
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(data, indent=2) + "\n")
    tmp.replace(path)


def log(*args):
    print(time.strftime("%Y-%m-%d %H:%M:%S"), *args, flush=True)


def request(model, prompt, key=""):
    if key:
        url = "https://api.groq.com/openai/v1/chat/completions"
        body = {"model":model,"messages":[{"role":"user","content":prompt}],
                "response_format":{"type":"json_object"},"max_completion_tokens":2048}
    else:
        url = "http://127.0.0.1:11435/api/generate"
        body = {"model":model,"prompt":prompt,"format":"json","stream":False,
                "keep_alive":0,"options":{"num_ctx":4096,"num_predict":256,"num_thread":3}}
    headers = {"Content-Type":"application/json","User-Agent":"LXRION-Nightfall/1.0"}
    if key:
        headers["Authorization"] = "Bearer " + key
    req = urllib.request.Request(url, data=json.dumps(body).encode(), headers=headers)
    with urllib.request.urlopen(req, timeout=360) as r:
        result = json.load(r)
    raw = result["choices"][0]["message"]["content"] if key else result["response"]
    choice = json.loads(raw)
    if not isinstance(choice, dict) or set(choice) != {"door","trim","light"}:
        raise ValueError("Unexpected design fields")
    if choice["door"] not in DOORS or choice["trim"] not in TRIM or choice["light"] not in SHADES:
        raise ValueError("Unsupported design material")
    return choice


def kit(x, side, choice):
    # Decorative facade elements only. No new collision or gameplay geometry.
    y = side * 52.32
    def surface(mat, pos, size):
        return {"kind":"surface","material":mat,"location":pos,"size":size}
    return [
        surface(choice["door"],[x,y,1.32],[3.25,.20,2.64]),
        surface(choice["trim"],[x-1.75,y-side*.10,1.35],[.22,.20,2.7]),
        surface(choice["trim"],[x+1.75,y-side*.10,1.35],[.22,.20,2.7]),
        surface(choice["trim"],[x,y-side*.10,2.78],[3.72,.20,.16]),
        surface("Lamp",[x,y-side*.28,2.67],[.55,.18,.14]),
        {"kind":"light","shade":choice["light"],"location":[x,y-side*.65,2.6],"watts":180}
    ]


def next_slot(details):
    # Do not overwrite or place another kit in an occupied facade footprint.
    for x, side in SLOTS:
        if all(abs(p["location"][0]-x)>4 or abs(p["location"][1]-side*52.32)>2
               for p in details["placements"]):
            return x, side
    return None


def commit_candidate(run, ref, parent, details, label):
    if len(details["placements"]) > MAX_DETAIL:
        raise ValueError("Detail budget exceeded")
    raw = (json.dumps(details, indent=2) + "\n").encode()
    if len(raw) > 65536:
        raise ValueError("Blob budget exceeded")
    index = run / "candidate.index"
    index.unlink(missing_ok=True)
    env = dict(os.environ, GIT_INDEX_FILE=str(index),
               GIT_AUTHOR_NAME="Nightfall local production",
               GIT_AUTHOR_EMAIL="nightfall@localhost",
               GIT_COMMITTER_NAME="Nightfall local production",
               GIT_COMMITTER_EMAIL="nightfall@localhost")
    git("read-tree", parent, env=env)
    blob = git("hash-object", "-w", "--stdin", data=raw).decode().strip()
    git("update-index","--add","--cacheinfo","100644",blob,DETAIL,env=env)
    tree = git("write-tree",env=env).decode().strip()
    candidate = git("commit-tree",tree,"-p",parent,"-m",label,env=env).decode().strip()
    index.unlink(missing_ok=True)
    git("update-ref", ref, candidate, parent)
    return candidate


def gui(run):
    import bpy
    from mathutils import Euler
    sys.path.insert(0,str(run))
    import LiveBlackwater as live
    original = live.validate
    def bounded(district, details):
        if details["schema"] != 1 or not isinstance(details["placements"], list):
            raise ValueError("Invalid detail schema")
        if len(details["placements"]) > MAX_DETAIL:
            raise ValueError("Autonomous preview capacity exceeded")
        parts = details["placements"]
        for i in range(0,max(1,len(parts)),64):
            original(district,{"schema":1,"placements":parts[i:i+64]})
    live.validate = bounded
    cfg = json.loads((run/"config.json").read_text())
    args = argparse.Namespace(project=REPO,inputs=INPUTS,ref=cfg["ref"],prepared=True)
    preview = live.ScenePreview(args)
    preview.refresh()

    # Attach existing tile textures in world coordinates, including meshes with no UVs.
    for mat in bpy.data.materials:
        name = mat.name.split(".")[0]
        textures = {"Asphalt":"asphalt","Concrete":"concrete","Brick":"brick"}
        if name not in textures:
            continue
        mat.use_nodes = True
        nodes = mat.node_tree.nodes
        links = mat.node_tree.links
        shader = next((n for n in nodes if n.type=="BSDF_PRINCIPLED"),None)
        if shader is None:
            continue
        geometry = nodes.new("ShaderNodeNewGeometry")
        scale = nodes.new("ShaderNodeVectorMath")
        scale.operation = "SCALE"
        scale.inputs["Scale"].default_value = .5
        links.new(geometry.outputs["Position"],scale.inputs[0])
        for suffix, target in (("color","Base Color"),("rough","Roughness")):
            path = INPUTS / (textures[name]+"-"+suffix+".png")
            if not path.is_file():
                log("TEXTURE MISSING",path.name)
                continue
            tex = nodes.new("ShaderNodeTexImage")
            tex.image = bpy.data.images.load(str(path),check_existing=True)
            if suffix == "rough":
                tex.image.colorspace_settings.name = "Non-Color"
            tex.projection = "BOX"
            tex.projection_blend = .2
            links.new(scale.outputs["Vector"],tex.inputs["Vector"])
            links.new(tex.outputs["Color"],shader.inputs[target])
        if not shader.inputs["Normal"].is_linked:
            noise = nodes.new("ShaderNodeTexNoise")
            noise.inputs["Scale"].default_value = 35
            links.new(geometry.outputs["Position"],noise.inputs["Vector"])
            bump = nodes.new("ShaderNodeBump")
            bump.inputs["Strength"].default_value = .22
            bump.inputs["Distance"].default_value = .025
            links.new(noise.outputs["Fac"],bump.inputs["Height"])
            links.new(bump.outputs["Normal"],shader.inputs["Normal"])
    def focus(x,side):
        for area,space in live.viewports():
            space.overlay.show_overlays = False
            space.clip_end = 600
            space.shading.color_type = "MATERIAL"
            space.shading.show_cavity = True
            space.shading.type = "SOLID" if cfg["solid"] else "MATERIAL"
            if not cfg["solid"]:
                space.shading.use_scene_world = False
                space.shading.use_scene_lights = False
            view = space.region_3d
            view.view_perspective = "PERSP"
            view.view_location = (x,side*52.32,2.4)
            view.view_rotation = Euler((1.35,0,3.14 if side==-1 else 0)).to_quaternion()
            view.view_distance = 19
            area.tag_redraw()
    focus(-122,-1)
    def acknowledge(status,revision,error=""):
        put(run/"viewport.json",{"status":status,"revision":revision,"error":error})
    acknowledge("ready",preview.commit)
    def tick():
        try:
            before = preview.commit
            target = head(cfg["ref"])
            if target != before:
                preview.refresh()
                if preview.commit != target:
                    raise RuntimeError("Preview revision was not accepted")
                focus_data = json.loads((run/"focus.json").read_text())
                focus(focus_data["x"],focus_data["side"])
                acknowledge("ready",target)
        except Exception as exc:
            acknowledge("rejected",target if "target" in locals() else "",type(exc).__name__)
        return 3.0
    bpy.app.timers.register(tick,first_interval=3)
    joystick = Path("/dev/input/by-id/usb-Sony_Interactive_Entertainment_DualSense_Wireless_Controller-if03-joystick")
    if joystick.exists():
        bpy.app.timers.register(live.DualSense(joystick).poll,first_interval=.2)
    log("AUTONOMOUS VIEWPORT READY",preview.commit)


def wait_ack(run, rev, process, seconds=180):
    until = time.monotonic()+seconds
    while time.monotonic()<until:
        if process.poll() is not None:
            raise RuntimeError("Blender exited; see viewport.log")
        if (run/"STOP").exists():
            raise InterruptedError("Stop requested")
        try:
            ack = json.loads((run/"viewport.json").read_text())
        except (OSError,ValueError):
            ack = {}
        if ack.get("revision")==rev:
            if ack.get("status")=="ready":
                return
            if ack.get("status")=="rejected":
                raise RuntimeError("Blender rejected candidate: "+ack.get("error",""))
        time.sleep(2)
    raise TimeoutError("No Blender acknowledgement")


def work(run, key):
    # Same lock as the manual production batch. Never run competing local jobs.
    with (BASE/"nightfall-autonomous.lock").open("a") as exclusive, (BASE/"nightfall-team.lock").open("a") as lock:
        fcntl.flock(exclusive,fcntl.LOCK_EX | fcntl.LOCK_NB)
        log("Waiting for previous production batch to release its lock")
        fcntl.flock(lock,fcntl.LOCK_EX)
        if (run/"STOP").exists():
            return
        cfg = json.loads((run/"config.json").read_text())
        ref = cfg["ref"]
        base_ref = cfg["base"]
        parent = head(base_ref)
        for filename in ("LiveBlackwater.py","AuthorAssets.py","ArtPalette.json"):
            (run/filename).write_bytes(git("show",parent+":native/Tools/"+filename))
        git("update-ref",ref,parent,"0"*40)
        prepared = BASE/"verification/blackwater-live.blend"
        if not prepared.is_file():
            raise FileNotFoundError(prepared)
        with (run/"viewport.log").open("a") as output:
            env = dict(os.environ,DISPLAY=":0",XAUTHORITY="/run/lxrion/Xauthority")
            process = subprocess.Popen(
                ["blender","--factory-startup","--disable-autoexec","-t","3",str(prepared),
                 "--python-exit-code","1","--python",str(Path(__file__).resolve()),
                 "--","--gui",str(run)],
                env=env,stdout=output,stderr=output,stdin=subprocess.DEVNULL,start_new_session=True)
        wait_ack(run,parent,process)
        log("Initial viewport accepted",parent)
        roles = [("TITAN","openai/gpt-oss-120b"),("SPECTRE","qwen/qwen3.8-27b")]
        for i in range(CAP):
            if (run/"STOP").exists():
                break
            if shutil.disk_usage(BASE).free < 50*1024**3:
                log("STOP: free disk reserve reached")
                break
            if head(ref)!=parent:
                raise RuntimeError("External branch writer detected")
            details = read(parent,DETAIL)
            if len(details["placements"])+6>MAX_DETAIL:
                log("STOP: scene budget reached")
                break
            slot = next_slot(details)
            if slot is None:
                log("STOP: no unoccupied facade slots")
                break
            x, side = slot
            role, model = roles[(i//2)%2] if key and i%2==0 else ("ATLAS","qwen2.5-coder:3b")
            remote = key if role!="ATLAS" else ""
            prompt = (
                "Design the decorative entrance of a fictional abandoned industrial warehouse "
                "in Nightfall. Existing facade x="+str(x)+", side="+str(side)+". "
                "Choose an attractive contrasting color scheme. No geometry or code. "
                'Return exactly JSON {"door":"Paint","trim":"Hazard","light":"amber"} '
                "with door from "+str(DOORS)+", trim from "+str(TRIM)+
                ", and light from "+str(SHADES)+". Existing placements: "+
                str(len(details["placements"]))+"."
            )
            try:
                log("DESIGN",role,model)
                choice = request(model,prompt,remote)
            except Exception as exc:
                log("DESIGN FAILED",role,type(exc).__name__)
                if not remote:
                    continue
                role,model = "FORGE","qwen2.5-coder:3b"
                try:
                    choice = request(model,prompt)
                except Exception as fallback:
                    log("LOCAL FALLBACK FAILED",type(fallback).__name__)
                    continue
            if (run/"STOP").exists():
                break
            put(run/("design-"+str(i)+".json"),choice)
            details["placements"].extend(kit(x,side,choice))
            put(run/"focus.json",{"x":x,"side":side})
            candidate = commit_candidate(run,ref,parent,details,"Art: "+role+" warehouse facade "+str(x)+"/"+str(side))
            try:
                wait_ack(run,candidate,process)
            except Exception:
                git("update-ref",ref,parent,candidate)
                log("ROLLED BACK",candidate)
                raise
            parent = candidate
            log("AUTO INTEGRATED",role,parent,"placements",len(details["placements"]))
        log("BOUNDED PRODUCTION FINISHED",parent,"viewport remains open")


def main():
    if "--gui" in sys.argv:
        gui(Path(sys.argv[sys.argv.index("--gui")+1]))
        return
    if "--worker" in sys.argv:
        work(Path(sys.argv[sys.argv.index("--worker")+1]),sys.stdin.readline().strip())
        return
    p = argparse.ArgumentParser()
    p.add_argument("--base",default="feature/nightfall-30-live-preview")
    p.add_argument("--solid",action="store_true")
    p.add_argument("--local-only",action="store_true")
    args = p.parse_args()
    os.umask(0o077)
    head(args.base)
    key = "" if args.local_only else getpass.getpass("Groq API key (Enter for local-only): ").strip()
    if key and not key.startswith("gsk_"):
        raise ValueError("Invalid Groq key format")
    run = Path(tempfile.mkdtemp(prefix="autonomous.",dir=BASE/"artifacts"))
    ref = "refs/heads/feature/nightfall-30-auto-"+run.name.split(".")[-1]
    put(run/"config.json",{"ref":ref,"base":args.base,"solid":args.solid})
    with (run/"production.log").open("a") as output:
        child = subprocess.Popen(
            [sys.executable,"-u",str(Path(__file__).resolve()),"--worker",str(run)],
            stdin=subprocess.PIPE,stdout=output,stderr=output,start_new_session=True)
        child.stdin.write((key+"\n").encode())
        child.stdin.close()
    print("PID:",child.pid)
    print("RUN:",run)
    print("MONITOR: tail -f "+str(run/"production.log"))
    print("STOP: touch "+str(run/"STOP"))


if __name__=="__main__":
    main()

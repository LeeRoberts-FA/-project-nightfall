"""Bounded autonomous Blackwater art production. No model-generated code execution."""
import argparse
import fcntl
import getpass
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import urllib.request
from concurrent.futures import ThreadPoolExecutor, wait, FIRST_COMPLETED

HOME = Path("/var/lib/lxrion")
REPO = HOME / "projects/nightfall"
BASE = HOME / "models/development/nightfall"
INPUTS = REPO / "native/Saved/BuildInputs"
DETAIL = "native/Content/Data/BlackwaterPreview.json"
DISTRICT = "native/Content/Data/Blackwater.json"
MAX_DETAIL = 128
CAP = 6
KIT_SIZE = 10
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
    with urllib.request.urlopen(req, timeout=90 if key else 360) as r:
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
        surface("Steel",[x,y-side*.13,.55],[3.1,.12,.08]),
        surface("Steel",[x,y-side*.13,1.15],[3.1,.12,.08]),
        surface("Steel",[x,y-side*.13,1.75],[3.1,.12,.08]),
        surface("Hazard",[x+2.2,y-side*.18,1.55],[.42,.10,.60]),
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
    import blf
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
            space.shading.show_cavity = cfg["solid"]
            space.shading.type = "SOLID" if cfg["solid"] else "MATERIAL"
            if not cfg["solid"]:
                space.shading.use_scene_world = False
                space.shading.use_scene_lights = True
            view = space.region_3d
            view.view_perspective = "PERSP"
            view.view_location = (x,side*52.32,2.4)
            view.view_rotation = Euler((1.22,0,3.14 if side==-1 else 0)).to_quaternion()
            view.view_distance = 13
            area.tag_redraw()
    focus(-122,-1)
    if not list(live.viewports()):
        raise RuntimeError("No interactive 3D viewport found")
    hud = {"title":"NIGHTFALL | LIVE PRODUCTION","line":"Preparing the textured world",
           "detail":"Autonomous art execution","color":(0.92,0.76,0.35,1)}
    def draw_hud():
        font = 0
        blf.enable(font,blf.SHADOW)
        blf.shadow(font,5,0,0,0,.95)
        blf.shadow_offset(font,2,-2)
        for y, size, text, color in (
            (108,22,hud["title"],(.95,.95,.95,1)),
            (78,18,hud["line"],hud["color"]),
            (52,15,hud["detail"],(.85,.92,1,1))):
            blf.size(font,size)
            blf.color(font,*color)
            blf.position(font,24,y,0)
            blf.draw(font,text)
        blf.disable(font,blf.SHADOW)
    bpy.types.SpaceView3D.draw_handler_add(draw_hud,(),"WINDOW","POST_PIXEL")
    def redraw():
        for area,_ in live.viewports():
            area.tag_redraw()
    def acknowledge(status,revision,error=""):
        put(run/"viewport.json",{"status":status,"revision":revision,"error":error})
    acknowledge("ready",preview.commit)
    pending = []
    pending_revision = ""
    revealed = 0
    reveal_total = 0
    last_job = None
    def append_visible(target):
        old_revision = preview.commit
        district = read(target,DISTRICT)
        details = read(target,DETAIL)
        live.validate(district,details)
        old = read(old_revision,DETAIL)["placements"]
        new = details["placements"]
        if (len(new)<=len(old) or new[:len(old)]!=old or
                district != read(old_revision,DISTRICT)):
            preview.checked = ""
            preview.refresh()
            return
        git("merge-base","--is-ancestor",old_revision,target)
        stage = bpy.data.collections.new("Nightfall staged additions")
        created = []
        try:
            for item in new[len(old):]:
                before = set(stage.objects)
                pos = live.location(item["location"])
                if item["kind"]=="surface":
                    preview.box(stage,"Construction · "+item["material"],pos,item["size"],item["material"])
                elif item["kind"]=="light":
                    preview.light(stage,"Construction · "+item["shade"],pos,item["shade"],item["watts"])
                else:
                    preview.model(stage,item["asset"],pos,item.get("yaw",0))
                added = set(stage.objects)-before
                if len(added)!=1:
                    raise RuntimeError("Unexpected construction object count")
                obj = next(iter(added))
                obj.hide_viewport = True
                created.append((obj,item))
            for obj,item in created:
                preview.layout.objects.link(obj)
                stage.objects.unlink(obj)
        except Exception:
            for obj,_ in created:
                if obj.name in bpy.data.objects and obj.name not in stage.objects:
                    light = obj.data if obj.type=="LIGHT" else None
                    bpy.data.objects.remove(obj,do_unlink=True)
                    if light and not light.users:
                        bpy.data.lights.remove(light)
            preview.remove_layout(stage)
            raise
        bpy.data.collections.remove(stage)
        pending.extend(created)
        preview.commit = target
        preview.checked = target
        preview.scene["nightfall_preview_revision"] = target
        preview.scene.name = "Blackwater development · "+target[:10]
        preview.report_ready()
    def tick():
        nonlocal pending_revision,revealed,reveal_total,last_job
        target = ""
        try:
            state_path = run/"status.json"
            state = json.loads(state_path.read_text()) if state_path.exists() else {}
            job = state.get("job")
            if job is not None and job != last_job:
                focus(state["x"],state["side"])
                last_job = job
            target = head(cfg["ref"])
            if pending and target != pending_revision:
                for obj,_ in pending:
                    obj.hide_viewport = False
                pending.clear()
            if target != preview.commit:
                pending.clear()
                append_visible(target)
                if preview.commit != target:
                    raise RuntimeError("Preview revision was not accepted")
                pending_revision = target
                revealed = 0
                reveal_total = len(pending)
                if not pending:
                    acknowledge("ready",target)
            if pending:
                obj,item = pending.pop(0)
                obj.hide_viewport = False
                revealed += 1
                label = item.get("material",item.get("shade",item.get("asset","detail")))
                hud.update(line=f'{state.get("agent","Worker")} | BUILDING {revealed}/{reveal_total}',
                           detail=f'Installed {label} · {target[:10]}',color=(.4,1,.64,1))
                log("VISIBLE CONSTRUCTION",revealed,reveal_total,label,target)
                if not pending:
                    acknowledge("ready",pending_revision)
                redraw()
                return .30
            phase = state.get("phase","Preparing")
            hud.update(line=f'{state.get("agent","Coordinator")} | {phase}',
                       detail=f'{state.get("model","Local art pipeline")} · revision {preview.commit[:10]}',
                       color=(.92,.76,.35,1))
            if phase=="Complete":
                hud["color"]=(.4,1,.64,1)
            redraw()
        except Exception as exc:
            pending.clear()
            acknowledge("rejected",target,type(exc).__name__)
            hud.update(line="CONSTRUCTION PAUSED",detail=type(exc).__name__,color=(1,.4,.3,1))
            redraw()
        return 1.0
    bpy.app.timers.register(tick,first_interval=1)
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
    cfg = json.loads((run/"config.json").read_text())
    previous = Path(cfg["previous"]) if cfg.get("previous") else None
    with (BASE/"nightfall-autonomous.lock").open("a") as exclusive, (BASE/"nightfall-team.lock").open("a") as lock:
        fcntl.flock(exclusive,fcntl.LOCK_EX if previous else fcntl.LOCK_EX | fcntl.LOCK_NB)
        log("Waiting for previous production batch to release its lock")
        fcntl.flock(lock,fcntl.LOCK_EX)
        if (run/"STOP").exists():
            return
        ref = cfg["ref"]
        base_ref = cfg["base"]
        if previous:
            previous_cfg = json.loads((previous/"config.json").read_text())
            previous_ref = previous_cfg["ref"]
            if not previous_ref.startswith("refs/heads/feature/nightfall-30-auto-"):
                raise ValueError("Invalid previous preview ref")
            try:
                head(previous_ref)
            except subprocess.CalledProcessError:
                log("Previous run never published a branch; using base")
            else:
                base_ref = previous_ref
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
        if previous:
            # Retire only the superseded generated viewport, never the user's other Blender windows.
            for entry in Path("/proc").iterdir():
                if not entry.name.isdigit():
                    continue
                try:
                    if entry.stat().st_uid != os.getuid():
                        continue
                    argv = (entry/"cmdline").read_bytes().split(b"\0")
                    args = [os.fsdecode(v) for v in argv if v]
                    if (args and Path(args[0]).name=="blender" and "--gui" in args
                            and args[args.index("--gui")+1:args.index("--gui")+2]==[str(previous)]):
                        os.kill(int(entry.name),signal.SIGTERM)
                        log("Retired previous generated viewport",entry.name)
                except (OSError,ValueError):
                    continue
        # Plan bounded non-overlapping slots before launching one local and one remote lane.
        original = read(parent,DETAIL)
        reserved = json.loads(json.dumps(original))
        slots = []
        for i in range(CAP):
            if len(reserved["placements"])+KIT_SIZE>MAX_DETAIL:
                break
            slot = next_slot(reserved)
            if slot is None:
                break
            slots.append(slot)
            reserved["placements"].extend(kit(*slot,{"door":"Paint","trim":"Hazard","light":"amber"}))

        def design(i,slot,role,model,remote):
            if (run/"STOP").exists():
                raise InterruptedError("Stop requested")
            x,side = slot
            prompt = (
                "Design a decorative entrance for a fictional abandoned industrial warehouse in Nightfall. "
                "Choose contrasting colors. No geometry or code. "
                'Return exactly JSON {"door":"Paint","trim":"Hazard","light":"amber"} '
                "with door from "+str(DOORS)+", trim from "+str(TRIM)+", light from "+str(SHADES)+
                ". Facade x="+str(x)+", side="+str(side)+"."
            )
            log("DESIGN",role,model,i)
            choice = request(model,prompt,remote)
            return i,x,side,role,model,choice

        def install(result):
            nonlocal parent
            i,x,side,role,model,choice = result
            if head(ref)!=parent:
                raise RuntimeError("External branch writer detected")
            if shutil.disk_usage(BASE).free < 50*1024**3:
                raise RuntimeError("Free disk reserve reached")
            details = read(parent,DETAIL)
            additions = kit(x,side,choice)
            if len(additions)!=KIT_SIZE or len(details["placements"])+KIT_SIZE>MAX_DETAIL:
                raise RuntimeError("Kit or scene budget exceeded")
            if any(abs(p["location"][0]-x)<=4 and abs(p["location"][1]-side*52.32)<=2
                   for p in details["placements"]):
                raise RuntimeError("Facade slot occupied")
            put(run/("design-"+str(i)+".json"),choice)
            details["placements"].extend(additions)
            status = {"job":i,"x":x,"side":side,"agent":role,"model":model,
                      "phase":"Constructing verified geometry"}
            put(run/"status.json",status)
            candidate = commit_candidate(run,ref,parent,details,"Art: "+role+" warehouse facade "+str(x)+"/"+str(side))
            try:
                wait_ack(run,candidate,process)
            except Exception:
                git("update-ref",ref,parent,candidate)
                log("ROLLED BACK",candidate)
                raise
            parent = candidate
            log("AUTO INTEGRATED",role,parent,"placements",len(details["placements"]))
            status["phase"] = "Installed and verified"
            put(run/"status.json",status)
            time.sleep(.5)

        local_pool = ThreadPoolExecutor(max_workers=1)
        remote_pool = ThreadPoolExecutor(max_workers=1)
        jobs = {}
        try:
            for i,slot in enumerate(slots):
                if key and i%2==0:
                    role,model = ("TITAN","openai/gpt-oss-120b") if i%4==0 else ("SPECTRE","qwen/qwen3.8-27b")
                    future = remote_pool.submit(design,i,slot,role,model,key)
                else:
                    role,model = ("ATLAS","qwen2.5-coder:3b")
                    future = local_pool.submit(design,i,slot,role,model,"")
                jobs[future] = i
            put(run/"status.json",{"phase":"Parallel design in progress","agent":"Coordinator","model":"Ollama and Groq" if key else "Ollama"})
            while jobs and not (run/"STOP").exists():
                done,_ = wait(jobs,timeout=1,return_when=FIRST_COMPLETED)
                for future in sorted(done,key=lambda f:jobs[f]):
                    i = jobs.pop(future)
                    if (run/"STOP").exists():
                        break
                    try:
                        result = future.result()
                    except Exception as exc:
                        log("DESIGN FAILED",i,type(exc).__name__)
                        continue
                    install(result)
        finally:
            local_pool.shutdown(wait=True,cancel_futures=True)
            remote_pool.shutdown(wait=True,cancel_futures=True)
        put(run/"status.json",{"phase":"Complete","agent":"Coordinator","model":"Production batch ended"})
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
    p.add_argument("--resume-latest",action="store_true",help="stop the preceding generated run and continue its branch")
    args = p.parse_args()
    os.umask(0o077)
    head(args.base)
    previous = None
    if args.resume_latest:
        candidates = [p for p in (BASE/"artifacts").glob("autonomous.*")
                      if p.is_dir() and (p/"config.json").is_file()]
        if candidates:
            previous = max(candidates,key=lambda p:p.stat().st_mtime)
    key = "" if args.local_only else (os.environ.get("GROQ_API_KEY","").strip() or
        getpass.getpass("Groq API key (Enter for local-only): ").strip())
    if key and not key.startswith("gsk_"):
        raise ValueError("Invalid Groq key format")
    run = Path(tempfile.mkdtemp(prefix="autonomous.",dir=BASE/"artifacts"))
    ref = "refs/heads/feature/nightfall-30-auto-"+run.name.split(".")[-1]
    put(run/"config.json",{"ref":ref,"base":args.base,"solid":args.solid,
                            "previous":str(previous) if previous else None})
    if previous:
        (previous/"STOP").touch()
        print("Resuming from previous run:",previous)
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

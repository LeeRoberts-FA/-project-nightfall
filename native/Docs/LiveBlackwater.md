# Live Blackwater development viewport

The HP preview uses Blender 5.1.2, the verified Nightfall FBX kit, and the tracked first-district layout. Explore terrain, warehouses, roads, floodworks, rail, the operative and infected rigs, and scene lighting. The preview does not run the Unreal gameplay or multiplayer simulation.

## Explore on the HP

The left DualSense stick moves the view and the right stick orbits it. Stick input arms from neutral. Blender's usual keyboard controls remain available. Use middle mouse to orbit, Shift with middle mouse to pan, and the wheel to zoom. Choose Rendered from Blender's Z shading menu to inspect scene lighting.

## Review changes in the running viewport

The preview follows the local `feature/nightfall-30-live-preview` ref. The current commit is shown in the Blender scene name. Review proposals against issue #30, the staged kit, and the first-district boundaries before committing them on this branch. Use `native/Content/Data/Blackwater.json` for existing landmark or patrol locations and `native/Content/Data/BlackwaterPreview.json` for visual preview placements.

Each preview detail entry uses a kind of `model`, `surface`, or `light`, and an XYZ location in meters. Models name an FBX from the approved kit and may specify a yaw. Surfaces use a project material and positive XYZ dimensions. Lights use one of the named scene colors and a bounded wattage. The preview validates the complete data before replacing the on-screen scene and retains the previous scene on failure. The refresh reads only JSON from the reviewed ref.

## Prepare and launch

Run on the HP in the existing desktop environment.

```sh
project=/var/lib/lxrion/projects/nightfall
tools=/var/lib/lxrion/models/development/nightfall/worktrees/issue-30-controller/native/Tools
evidence=/var/lib/lxrion/models/development/nightfall/verification
pad=/dev/input/by-id/usb-Sony_Interactive_Entertainment_DualSense_Wireless_Controller-if03-joystick

blender -b --factory-startup --disable-autoexec -t 2 --python-exit-code 1 \
  --python "$tools/LiveBlackwater.py" -- \
  --project "$project" --inputs "$project/native/Saved/BuildInputs" \
  --save "$evidence/blackwater-live.blend"

blender --factory-startup --disable-autoexec -t 3 "$evidence/blackwater-live.blend" \
  --python-exit-code 1 --python "$tools/LiveBlackwater.py" -- \
  --project "$project" --inputs "$project/native/Saved/BuildInputs" \
  --prepared --joystick "$pad"
```

## Watch from Kali

A separate Kali system can receive the HP's window-only video through the existing authenticated SSH connection. Use the HP host key already pinned on that Kali system. Verify the running preview's X11 window with `xprop -id WINDOW _NET_WM_PID WM_NAME` on the HP before streaming. At qualification the window was `0x800002`, belonging to Blender PID 13195 with `blackwater-live` in its name. Repeat the check after restarting Blender.

```sh
ssh -T -o StrictHostKeyChecking=yes -o HostKeyAlias=lxrion-native-hp lxrion@192.168.1.243 \
  'env DISPLAY=:0 XAUTHORITY=/run/lxrion/Xauthority ffmpeg -nostdin -loglevel error -f x11grab -window_id 0x800002 -framerate 8 -i :0 -vf scale=960:-2 -threads 2 -an -c:v libx264 -preset ultrafast -tune zerolatency -f mpegts -' |
  ffplay -fflags nobuffer -flags low_delay -i -
```

The stream carries video. The controller, mouse, and keyboard operate on the HP desktop. See [live development status](https://github.com/LeeRoberts-FA/-project-nightfall/blob/feature/nightfall-30-live-monitor/native/Docs/LiveDevelopment.md) for worker and regression evidence.

# Watch Blackwater development

The HP owner can inspect development over the existing authenticated SSH connection. The monitor reads the active proposal writer, model name, output, native and browser regression receipts, Git commits, bounded error excerpts, process CPU and resident memory, and host load and free space.

Run this on the HP for a snapshot or add `--follow` for live updates.

```sh
python3 /var/lib/lxrion/models/development/nightfall/worktrees/issue-30-live-monitor/native/Tools/MonitorDevelopment.py --follow
```

From a separate Kali machine, use its existing authorized LXRION SSH identity and independently pinned HP host key.

```sh
ssh -T -o StrictHostKeyChecking=yes -o HostKeyAlias=lxrion-native-hp lxrion@192.168.1.243 \
  'python3 /var/lib/lxrion/models/development/nightfall/worktrees/issue-30-live-monitor/native/Tools/MonitorDevelopment.py --follow'
```

The address is the HP WLAN address observed during qualification. Use the known address for the currently booted LXRION host. The alternate Kali installation on the same HP cannot watch LXRION while the HP is booted into Kali.

The monitor identifies an Ollama CLI proposal only when its actual stdout points to a Nightfall artifact. Coordinator-managed task IDs require coordinator receipts. Model runner residency does not establish that a particular assignment is active. Review the bounded file excerpts with the registered task record, exact commit and controller acceptance evidence.

Use the [live Blender preview](https://github.com/LeeRoberts-FA/-project-nightfall/blob/feature/nightfall-30-live-preview/native/Docs/LiveBlackwater.md) for the scene. Both views run in the owner's existing session.

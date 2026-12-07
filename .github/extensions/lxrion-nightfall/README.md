# LXRION Nightfall Copilot extension

This repository-scoped Copilot CLI extension adds a session-start guardrail and a
read-only `lxrion_nightfall_stack_status` tool. It points game work at the existing
native Unreal project and reuses the checked-in Nightfall agent profiles without
copying or broadening their scopes.

The status tool reads the native `.uproject`, lists `.github/agents/*.agent.md`,
checks local executable presence, and points to existing build/asset/AI helpers. It
never launches them, reads credentials, makes network calls, installs packages,
or runs model inference.

## Integration boundaries

- Codex CLI presence is reported separately from Codex MCP connections. MCP and
  skill availability remain controlled by the Copilot host; this extension does
  not read host configuration or credentials.
- Groq is deliberately not probed or called. Hosted inference may incur usage or
  charges and requires a separately approved integration.
- AMD ROCm, NVIDIA `nvidia-smi`, Blender, Ollama, and Unreal Editor are reported
  only as local executable availability, not as proof of compatible hardware,
  installed assets, or a working project.
- The Nightfall agent files currently target the browser client. They must not be
  treated as Unreal specialists or redirected outside their stated scopes.
- The integration inventory cannot enroll or control Unreal MCP. Use the existing
  engine integration only when it is exposed and connected by the host.

The extension uses the Copilot CLI SDK supplied by the host and adds no packages.

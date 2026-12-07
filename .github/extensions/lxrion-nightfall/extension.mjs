// LXRION Nightfall development stack coordinator.

import { joinSession } from "@microsoft/copilot-sdk/extension";
import { collectNightfallStatus } from "./status.mjs";

await joinSession({
    tools: {
        definitions: [
            {
                name: "lxrion_nightfall_stack_status",
                description:
                    "Read-only inventory of this Nightfall checkout's native project, project agents, and local development-tool executables. Does not read credentials, start processes, call external services, or install software.",
                parameters: {
                    type: "object",
                    properties: {},
                    additionalProperties: false,
                },
                handler: async () => JSON.stringify(collectNightfallStatus(process.cwd()), null, 2),
            },
        ],
    },
    hooks: {
        onSessionStart: async () => ({
            additionalContext: [
                "LXRION Nightfall coordinator: prefer the existing native Unreal project under native/ for game work.",
                "Use the lxrion_nightfall_stack_status tool only to inspect repository files and known executable availability; its inventory does not imply an MCP connection or service authorization.",
                "Use a Nightfall specialist only when its checked-in agent profile matches the task. The current profiles are browser-game specialists, not Unreal specialists.",
                "Use only host-visible skills and integrations. Never read or copy credentials, silently invoke hosted Groq inference, install packages, or assume an Unreal MCP connection.",
                "Preserve existing assets and project architecture. Validate every code change; do not claim Unreal Editor validation unless it actually ran.",
            ].join("\n"),
        }),
    },
});

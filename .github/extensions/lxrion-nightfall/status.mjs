import { existsSync, readdirSync, readFileSync } from "node:fs";
import { delimiter, join } from "node:path";

const AGENT_DIRECTORY = join(".github", "agents");
const NATIVE_PROJECT = join("native", "ProjectNightfall.uproject");

const TOOLS = {
    codexCli: ["codex"],
    unrealEditor: ["UnrealEditor", "UnrealEditor.exe"],
    blender: ["blender", "blender.exe"],
    ollama: ["ollama", "ollama.exe"],
    amdRocm: ["rocminfo", "rocm-smi", "rocminfo.exe", "rocm-smi.exe"],
    nvidiaSmi: ["nvidia-smi", "nvidia-smi.exe"],
};

function commandExists(names, pathValue, pathDelimiter, exists) {
    if (!pathValue) return false;
    for (const directory of pathValue.split(pathDelimiter).filter(Boolean)) {
        for (const name of names) {
            if (exists(join(directory, name))) return true;
        }
    }
    return false;
}

export function collectNightfallStatus(root, options = {}) {
    const platform = options.platform ?? process.platform;
    const pathValue = options.pathValue ?? process.env.PATH ?? "";
    const pathDelimiter = options.pathDelimiter ?? (platform === "win32" ? ";" : delimiter);
    const exists = options.exists ?? existsSync;
    const readFile = options.readFile ?? readFileSync;
    const readDirectory = options.readDirectory ?? readdirSync;
    const projectPath = join(root, NATIVE_PROJECT);
    let engineAssociation = null;

    if (exists(projectPath)) {
        try {
            engineAssociation = JSON.parse(readFile(projectPath, "utf8")).EngineAssociation ?? null;
        } catch {
            engineAssociation = "invalid-project-json";
        }
    }

    const agentDirectory = join(root, AGENT_DIRECTORY);
    const agents = exists(agentDirectory)
        ? readDirectory(agentDirectory)
            .filter((name) => name.endsWith(".agent.md"))
            .sort()
        : [];

    const localExecutables = Object.fromEntries(
        Object.entries(TOOLS).map(([name, candidates]) => [
            name,
            commandExists(candidates, pathValue, pathDelimiter, exists),
        ]),
    );

    return {
        project: {
            nativeUnrealProject: exists(projectPath),
            engineAssociation,
        },
        projectAgents: agents,
        localExecutables,
        projectHelpers: {
            unrealBuildAndBlenderImport: exists(join(root, "native", "Tools", "BuildNightfall.py")),
            nvidiaDlssStager: exists(join(root, "native", "Tools", "StageNvidiaDLSS.py")),
            ollamaProposalWorkflow: exists(join(root, ".github", "workflows", "open-weights-builders.yml")),
            optionalGroqPrototype: exists(join(root, "native", "Tools", "AutonomousNightfall.py")),
        },
        hostManagedIntegrations: {
            codexMcp: "not-inspected; codexCli reports only local executable presence",
            impeccableDesignSkill: "not-inspected; use only skills exposed by the Copilot host",
            unrealEngineMcp: "not-inspected; this repository tool cannot inspect or connect MCP servers",
            groq: "not-probed; no credentials are read and no hosted inference is requested",
        },
    };
}

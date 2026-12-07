'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { test } = require('node:test');

test('LXRION inventory reports project agents and local tools without reading credentials', async () => {
    const { collectNightfallStatus } = await import(
        '../.github/extensions/lxrion-nightfall/status.mjs'
    );
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'nightfall-lxrion-'));

    try {
        fs.mkdirSync(path.join(root, 'native', 'Tools'), { recursive: true });
        fs.writeFileSync(
            path.join(root, 'native', 'ProjectNightfall.uproject'),
            JSON.stringify({ EngineAssociation: '5.8' }),
        );
        fs.writeFileSync(path.join(root, 'native', 'Tools', 'StageNvidiaDLSS.py'), '');
        fs.mkdirSync(path.join(root, '.github', 'workflows'), { recursive: true });
        fs.writeFileSync(path.join(root, '.github', 'workflows', 'open-weights-builders.yml'), '');
        fs.mkdirSync(path.join(root, '.github', 'agents'), { recursive: true });
        fs.writeFileSync(
            path.join(root, '.github', 'agents', 'nightfall-graphics.agent.md'),
            'browser specialist',
        );
        const bin = path.join(root, 'bin');
        fs.mkdirSync(bin);
        const executable = process.platform === 'win32' ? 'ollama.exe' : 'ollama';
        fs.writeFileSync(path.join(bin, executable), '');

        const status = collectNightfallStatus(root, {
            pathValue: bin,
            platform: process.platform,
        });

        assert.deepEqual(status.project, {
            nativeUnrealProject: true,
            engineAssociation: '5.8',
        });
        assert.deepEqual(status.projectAgents, ['nightfall-graphics.agent.md']);
        assert.equal(status.localExecutables.ollama, true);
        assert.equal(status.localExecutables.blender, false);
        assert.equal(status.projectHelpers.nvidiaDlssStager, true);
        assert.equal(status.projectHelpers.ollamaProposalWorkflow, true);
        assert.match(status.hostManagedIntegrations.groq, /not-probed/);
        assert.equal(JSON.stringify(status).includes('GROQ_API_KEY'), false);
        assert.equal(JSON.stringify(status).includes('OPENAI_API_KEY'), false);
    } finally {
        fs.rmSync(root, { recursive: true, force: true });
    }
});

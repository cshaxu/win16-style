const assert = require('node:assert/strict');
const { spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { headlessRun, ownedCommand } = require('../../tools/headless_run');

async function main() {
    const { values } = parseArgs({ options: {
        x86: { type: 'string' }, x64: { type: 'string' }, 'log-root': { type: 'string' },
    } });
    assert(values.x86 && values.x64 && values['log-root'], 'expected --x86, --x64 and --log-root');
    const arches = ['x86', 'x64'];
    const trees = Object.fromEntries(arches.map((arch) => [arch, fs.realpathSync(values[arch])]));
    const logs = path.resolve(values['log-root']);
    fs.mkdirSync(logs, { recursive: true });
    const fixture = (arch, file) => path.join(trees[arch], file);
    const owner = headlessRun();

    async function run(label, exe, args) {
        const output = path.join(logs, label + '.stdout');
        const error = path.join(logs, label + '.stderr');
        const record = path.join(logs, label + '.process');
        const out = fs.openSync(output, 'w');
        let err;
        let worker;
        try {
            err = fs.openSync(error, 'w');
            worker = spawn(owner, ownedCommand(60, exe, args), {
                cwd: path.dirname(exe), windowsHide: true, stdio: ['ignore', out, err],
            });
        } finally {
            fs.closeSync(out);
            if (err !== undefined) fs.closeSync(err);
        }
        fs.writeFileSync(record, `pid=${worker.pid} start=${new Date().toISOString()}\n`);
        const code = await new Promise((resolve, reject) => {
            worker.once('error', reject);
            worker.once('close', resolve);
        });
        fs.appendFileSync(record, `exit=${code}\n`);
        assert(code !== 124, `${label} exceeded fixture deadline`);
        assert.equal(code, 0, `${label} failed: ${code}; see ${logs}`);
        process.stdout.write(fs.readFileSync(output));
    }

    const image = (arch) => fixture(arch, 'shared-image-machine.exe');
    const direct = (arch) => fixture(arch, 'shared-hook-payload_direct.exe');
    const helper = (arch) => fixture(arch, 'shared-cross-payload.exe');
    for (const from of arches) {
        await run(`image-${from}`, image(from), arches.map(image));
        for (const to of arches) {
            await run(`direct-${from}-${to}`, direct(from), [direct(to)]);
            const payload = [helper(to), fixture(to, 'cross-helper.dll')];
            await run(`helper-${from}-${to}`, helper(from), [...payload, from === to ? 'same' : 'helper']);
            if (from !== to) await run(`reject-${from}-${to}`, helper(from), [...payload, 'reject']);
        }
    }
    await run('low-exhaustion', direct('x64'), [direct('x64'), '--exhaust-low']);
    console.log('PASS shared matrix: machine access, four direct pairs, four helper/staging pairs, two rejections, low-address exhaustion');
}

main().catch((error) => {
    console.error(error.message);
    process.exitCode = 1;
});

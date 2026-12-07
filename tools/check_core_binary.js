const assert = require('node:assert/strict');
const { createHash } = require('node:crypto');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { parseArgs } = require('node:util');
const { PeImage, machines, systemCrt } = require('./pe_image');

function main() {
    const { values } = parseArgs({ options: {
        arch: { type: 'string' },
        'build-root': { type: 'string', default: join(__dirname, '../build/.ninja') },
    } });
    const { arch } = values;
    assert(arch === 'x86' || arch === 'x64', 'expected --arch x86 or x64');
    const bits = arch === 'x86' ? 32 : 64;
    const raw = readFileSync(join(values['build-root'], arch, `ntw16s${bits}.dll`));
    const plan = JSON.parse(readFileSync(join(__dirname, '../docs/etc/import/abi-decisions.json'), 'utf8'));
    const symbols = [...new Set(plan.exports.filter((item) => item.decision === 'retain-public').map((item) => item.symbol))].sort();
    const expected = new Map(symbols.map((name, i) => [name, i + 2]));
    for (const [name, ordinal] of Object.entries({
        Ntw16sShowModernFileDialog: 33, Ntw16sGlobalHook: 34, Ntw16sGlobalHost: 35, Ntw16sWindowAttach: 36,
        Ntw16sGlobalThread: 37, Ntw16sWindowThreadHook: 39,
    })) expected.set(name, ordinal);

    const image = new PeImage(raw);
    assert.equal(image.machine, machines[arch], 'PE machine mismatch');
    assert(image.dll, 'core PE must be a DLL');
    const { named, live } = image.exports();
    assert.equal(named.size, 37, 'PE exports differ from standalone core plan');
    assert.deepEqual(named, expected, 'PE ordinal map differs from core plan');
    assert.deepEqual(live, new Set([1, ...expected.values()]), 'helper ordinal 1 must be present and NONAME');
    const imports = image.imports();
    const native = new Set(['kernel32.dll', 'user32.dll', 'gdi32.dll', 'comctl32.dll', 'comdlg32.dll', 'shell32.dll',
        'ole32.dll', 'oleaut32.dll', 'dwmapi.dll', 'uxtheme.dll', 'advapi32.dll', 'msimg32.dll', 'winspool.drv',
        'activeds.dll', 'shcore.dll', `ntwshk${bits}.dll`]);
    assert(imports.every((item) => native.has(item.toLowerCase()) || systemCrt(item)), 'forbidden external/compiler runtime import');
    console.log(JSON.stringify({
        status: 'PE PASS', architecture: arch, public_exports: named.size,
        ordinals: '1 NONAME helper; 2..32 core; 33 modern dialog; 34 global hook; 35 global host; 36 window attach; 37 global thread; 39 window thread hook',
        imports, sha256: createHash('sha256').update(raw).digest('hex'),
    }));
}

try {
    main();
} catch (error) {
    console.error('Core PE FAIL:', error.message);
    process.exitCode = 1;
}

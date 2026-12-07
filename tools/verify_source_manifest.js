const { execFileSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { strict: assert } = require('node:assert');

const sha = (data) => createHash('sha256').update(data).digest('hex');
const reviewed = (item, ...fields) => fields.every((key) => typeof item[key] === 'string' && item[key].trim());
const hex = (value, length) => typeof value === 'string' && value.length === length && !/[^0-9a-f]/.test(value);
const localPath = (name) => name.startsWith('src/') || name.startsWith('tests/');

function safePath(name) {
    assert(typeof name === 'string' && name && !/[\\:\0]/.test(name), 'empty or noncanonical path');
    assert(name.split('/').every((part) => part && part !== '.' && part !== '..' && !/[ .]$/.test(part)),
        'unsafe path or Windows path alias');
    return name;
}

function indexEntries(manifest, minhook = false) {
    const entries = new Map();
    const destinations = new Map();
    for (const item of manifest.entries) {
        const source = safePath(item.source);
        assert(!entries.has(source), 'duplicate source');
        if (minhook) assert(source.startsWith('minhook/'), 'foreign MinHook source');
        entries.set(source, item);
        assert(hex(item.blob, 40) && hex(item.sha256, 64), 'invalid source digest');
        assert(Number.isSafeInteger(item.size) && item.size >= (minhook ? 1 : 0), 'invalid source size');
        assert(item.mode === '100644' || (!minhook && item.mode === '100755'), 'invalid source mode');
        assert(reviewed(item, 'notice', 'reason', 'receiver'), 'missing disposition owner/notice/reason');
        const imported = minhook ? ['retain', 'adapt'] : ['retain', 'adapt', 'replace'];
        if (imported.includes(item.action)) {
            const destination = safePath(item.destination);
            assert(minhook ? destination.startsWith('src/lib-win32/process-hook/') : localPath(destination),
                'foreign import destination');
            const folded = destination.toLowerCase();
            assert(!destinations.has(folded), 'duplicate destination');
            destinations.set(folded, destination);
        } else {
            assert(!minhook && ['exclude', 'reference'].includes(item.action), 'invalid disposition');
            assert(item.destination === null, 'excluded/reference source has destination');
        }
    }
    return { entries, destinations: new Set(destinations.values()) };
}

function thirdParty(manifest, files) {
    assert(manifest.schema === 1 && manifest.source_repository === 'https://github.com/TsudaKageyu/minhook.git' &&
        manifest.source_commit === 'c3fcafdc10146beb5919319d0683e44e3c30d537' && manifest.source_tag === 'v1.3.4',
        'unreviewed MinHook identity');
    const license = 'src/lib-win32/process-hook/minhook/LICENSE.txt';
    assert.equal(manifest.license_destination, license, 'missing MinHook license identity');
    assert.equal(manifest.entries.length, 14, 'MinHook coverage changed');
    const { entries } = indexEntries(manifest, true);
    for (const item of entries.values()) {
        const raw = files.get(item.destination);
        assert(raw, 'missing MinHook local file');
        if (item.action === 'retain') {
            assert(raw.length === item.size && sha(raw) === item.sha256, 'retained MinHook bytes changed');
        }
    }
    const licenseEntry = entries.get('minhook/LICENSE.txt');
    assert(licenseEntry?.destination === license && licenseEntry.action === 'retain', 'MinHook license not retained');
    return entries;
}

function verifyDecisions(manifest, inventory, abi) {
    assert.equal(manifest.schema, 1, 'unknown manifest schema');
    const pinned = /^# source-commit: ([0-9a-f]{40})$/m.exec(inventory)?.[1];
    assert(pinned && manifest.source_commit === pinned, 'source commit mismatch');
    assert.equal(manifest.git_object_format, 'sha1', 'unknown object format');
    assert(['not-imported', 'partial', 'imported'].includes(manifest.import_status), 'invalid import state');
    const { entries, destinations } = indexEntries(manifest);
    let seedCount = 0;
    for (const line of inventory.split('\n')) {
        if (!line || line.startsWith('#')) continue;
        const row = /^(100[0-7]{3}) blob ([0-9a-f]{40})\s+(\d+)\t(.+)$/.exec(line);
        assert(row, 'invalid seed row');
        const [, mode, blob, size, name] = row;
        const item = entries.get(name);
        assert(item && item.mode === mode && item.blob === blob && item.size === Number(size), 'seed missing or mismatched');
        seedCount++;
    }
    assert(manifest.seed_count === seedCount && seedCount === 105 && entries.size === 124, 'frozen coverage changed');
    for (const name of ['frame_buttons.h', 'control_glyphs.h', 'combo_glyph.h', 'menu_glyphs.h', 'scroll_glyphs.h']) {
        assert.equal(entries.get('src/ntw16s-dll/' + name)?.action, 'retain', 'original resource must be retained byte-exact');
    }
    assert.equal(manifest.includes.length, 294, 'include coverage changed');
    for (const edge of manifest.includes) {
        assert(entries.has(edge.source) && Number.isSafeInteger(edge.line) && edge.line > 0, 'invalid include owner/location');
        assert(edge.include && ['local-reviewed-seed', 'excluded-source-boundary', 'excluded-original-native-classifier',
            'SDK-or-toolchain'].includes(edge.disposition), 'unresolved include');
        if (edge.disposition === 'SDK-or-toolchain') continue;
        const targets = Array.isArray(edge.target) ? edge.target : [edge.target];
        assert(targets.length && targets.every((target) => entries.has(target)), 'include target not reviewed');
        if (edge.disposition.startsWith('excluded')) {
            assert(targets.every((target) => entries.get(target).action === 'exclude'), 'excluded edge would import source');
        }
    }
    assert(abi.schema === 1 && abi.source_commit === manifest.source_commit && abi.source_abi === 2 &&
        abi.standalone_abi === 3, 'ABI identity mismatch');
    assert(abi.exports.length === 34 && new Set(abi.exports.map((item) => item.symbol)).size === 33,
        'ABI export coverage changed');
    const declarations = new Map();
    for (const item of abi.exports) {
        assert(entries.has(item.source_header) && item.source_blob === entries.get(item.source_header).blob, 'ABI source mismatch');
        const expected = ['Ntw16sBindNativeApi', 'Ntw16sBindComboInfoApi'].includes(item.symbol) ? 'private-internal' : 'retain-public';
        assert(item.decision === expected && item.declaration && item.reason, 'ABI decision mismatch');
        const prior = declarations.get(item.symbol);
        if (prior) assert(prior.declaration === item.declaration && prior.decision === item.decision, 'conflicting duplicate ABI declaration');
        declarations.set(item.symbol, item);
    }
    assert(abi.helper.ordinal === 1 && abi.helper.noname === true && abi.helper.symbol === 'Ntw16sFinishHelper',
        'helper ABI mismatch');
    return { entries, destinations };
}

function validate(manifest, inventory, abi, receipts, files, external = new Map()) {
    const { entries, destinations } = verifyDecisions(manifest, inventory, abi);
    assert.equal(receipts.schema, 1, 'invalid receipts schema');
    const externalDestinations = new Set(Array.from(external.values(), (item) => item.destination));
    const seen = new Set();
    const folded = new Set();
    for (const receipt of receipts.files) {
        const name = safePath(receipt.path);
        const key = name.toLowerCase();
        assert(localPath(name) && !folded.has(key), 'invalid/duplicate receipt path');
        seen.add(name);
        folded.add(key);
        assert(reviewed(receipt, 'review', 'notice'), 'receipt missing review/notice');
        const raw = files.get(name);
        assert(raw && sha(raw) === receipt.sha256, 'local content digest mismatch: ' + name);
        if (/\.[ch]$/i.test(name)) assert(!raw.includes('\r\n'), 'source text must use LF');
        if (receipt.source === null) {
            assert(receipt.source_blob === null && receipt.disposition === 'authored', 'invalid authored receipt');
            assert(!destinations.has(name) && !externalDestinations.has(name), 'authored receipt bypasses source disposition');
            continue;
        }
        const item = entries.get(receipt.source) ?? external.get(receipt.source);
        assert(item && name === item.destination && receipt.source_blob === item.blob && receipt.disposition === item.action,
            'receipt/source disposition mismatch');
        if (item.action === 'retain') assert.equal(receipt.sha256, item.sha256, 'retained source is not byte exact');
        if (item.action === 'replace') assert.notEqual(receipt.sha256, item.sha256, 'restricted source bytes copied');
    }
    for (const name of files.keys()) {
        if (name.startsWith('src/') || destinations.has(name)) assert(seen.has(name), 'unreceipted local import');
    }
    if (manifest.import_status === 'not-imported') assert(!receipts.files.length && !files.size, 'files present before import admission');
    if (manifest.import_status === 'imported') {
        for (const name of destinations) assert(seen.has(name), 'incomplete final import');
    }
    for (const name of externalDestinations) assert(seen.has(name), 'missing third-party receipt');
    for (const name of seen) {
        if (name.includes('/injection/detours/') && !name.endsWith('LICENSE.md')) {
            assert(seen.has('src/ntw16s-dll/injection/detours/LICENSE.md'), 'Detours license missing');
        }
    }
    return [entries.size, manifest.includes.length, seen.size];
}

function checkSource(manifest, repository, prefix = '') {
    const git = (args, input) => execFileSync('git', ['-C', repository, ...args],
        { input, timeout: 30000, maxBuffer: 32 * 1024 * 1024 });
    const tree = new Map();
    for (const line of git(['ls-tree', '-r', '-l', manifest.source_commit]).toString('utf8').trimEnd().split(/\r?\n/)) {
        const separator = line.indexOf('\t');
        assert(separator > 0, 'invalid fixed source tree row');
        tree.set(line.slice(separator + 1), line.slice(0, separator).trim().split(/\s+/));
    }
    const batch = git(['cat-file', '--batch'], manifest.entries.map((item) => item.blob + '\n').join(''));
    let offset = 0;
    for (const item of manifest.entries) {
        const name = item.source.startsWith(prefix) ? item.source.slice(prefix.length) : item.source;
        assert.deepEqual(tree.get(name), [item.mode, 'blob', item.blob, String(item.size)], 'fixed source tree differs');
        const end = batch.indexOf(10, offset);
        assert(end >= offset, 'missing fixed source blob header');
        assert.equal(batch.toString('ascii', offset, end), `${item.blob} blob ${item.size}`, 'fixed source blob header differs');
        offset = end + 1;
        const raw = batch.subarray(offset, offset + item.size);
        offset += item.size;
        assert(batch[offset++] === 10 && raw.length === item.size && sha(raw) === item.sha256, 'fixed source bytes differ');
    }
    assert.equal(offset, batch.length, 'unexpected fixed source blob data');
    const count = manifest.entries.length;
    console.log(`Source research PASS: ${count}/${count} fixed tree/blob/size/SHA-256`);
}

function selfTest(manifest, inventory, abi, localFiles) {
    const cases = [
        [(m) => { m.source_commit = '0'.repeat(40); }, /source commit mismatch/],
        [(m) => m.entries.shift(), /seed missing or mismatched|frozen coverage changed/],
        [(m) => m.entries.push(structuredClone(m.entries[0])), /duplicate source/],
        [(m) => { m.entries[0].source = '../escape'; }, /unsafe path/],
        [(m) => { m.entries[0].receiver = ''; }, /missing disposition/],
        [(m) => { m.entries[0].sha256 = 'bad'; }, /invalid source digest/],
        [(m) => { m.entries[0].blob = '0'.repeat(40); }, /seed missing or mismatched/],
        [(m) => Object.assign(m.includes[0], { target: 'missing.h', disposition: 'local-reviewed-seed' }), /include target not reviewed/],
        [(m) => m.includes.pop(), /include coverage changed/],
        [(_, a) => { a.standalone_abi = 2; }, /ABI identity mismatch/],
        [(_, a) => a.exports.pop(), /ABI export coverage changed/],
        [(_, a) => { a.helper.ordinal = 2; }, /helper ABI mismatch/],
        [(m) => { m.entries.find((e) => e.source.endsWith('frame_buttons.h')).action = 'replace'; }, /original resource/],
        [(m) => {
            const combo = m.entries.find((e) => e.source.endsWith('combo_glyph.h'));
            m.entries.find((e) => e.source.endsWith('control_glyphs.h')).destination = combo.destination.toUpperCase()
                .replace(/^SRC\//, 'src/');
        }, /duplicate destination/],
        [(m) => Object.assign(m.entries.find((e) => e.source === 'src/common/rpc/local_binding.h'),
            { action: 'adapt', destination: 'src/ntw16s-dll/forbidden.h' }), /excluded edge/],
        [(_, a) => { a.exports.find((e) => e.source_header.endsWith('theme.h')).declaration = 'conflicting declaration'; },
            /conflicting duplicate ABI declaration/],
    ];
    for (const [mutate, expected] of cases) {
        const m = structuredClone(manifest);
        const a = structuredClone(abi);
        mutate(m, a);
        assert.throws(() => verifyDecisions(m, inventory, a), expected, String(expected));
    }

    const partial = { ...structuredClone(manifest), import_status: 'partial' };
    const entry = partial.entries.find((item) => item.source.endsWith('frame_buttons.h'));
    const name = entry.destination;
    const raw = localFiles.get(name);
    const receipt = { path: name, source: entry.source, source_blob: entry.blob, disposition: 'retain',
        sha256: sha(raw), review: 'byte-exact source fixture', notice: 'original provenance retained' };
    const receipts = { schema: 1, files: [receipt] };
    const files = new Map([[name, raw]]);
    validate(partial, inventory, abi, receipts, files);
    const crlf = Buffer.from(raw.toString('latin1').replaceAll('\n', '\r\n'), 'latin1');
    assert(!raw.equals(crlf), 'LF fixture missing newlines');
    assert.throws(() => validate(partial, inventory, abi, { schema: 1, files: [{ ...receipt, sha256: sha(crlf) }] },
        new Map([[name, crlf]])), /source text must use LF/);
    console.log('Source LF SelfTest PASS: matching CRLF receipt rejected');

    const replaceBytes = (bytes) => new Map([[name, Buffer.from(bytes)]]);
    const test = (r, f = files, m = partial) => validate(m, inventory, abi, { schema: 1, files: r }, f);
    assert.throws(() => test([receipt], replaceBytes('changed')), /local content digest mismatch/);
    const replacement = replaceBytes('authored replacement');
    assert.throws(() => test([{ ...receipt, sha256: sha(replacement.get(name)) }], replacement), /retained source is not byte exact/);
    assert.throws(() => test([]), /unreceipted local import/);
    assert.throws(() => test([{ ...receipt, path: 'src/../outside.c' }]), /unsafe path/);
    assert.throws(() => test([receipt, receipt]), /duplicate receipt path/);
    assert.throws(() => test([{ ...receipt, notice: '' }]), /receipt missing review/);
    const m = structuredClone(partial);
    const detours = m.entries.find((item) => item.source.endsWith('detours/creatwth.cpp'));
    Object.assign(detours, { action: 'adapt', destination: 'src/ntw16s-dll/injection/detours/creatwth.cpp' });
    const detourReceipt = { ...receipt, path: detours.destination, source: detours.source,
        source_blob: detours.blob, disposition: 'adapt', notice: 'MIT-Detours' };
    assert.throws(() => test([receipt, detourReceipt], new Map([...files, [detours.destination, raw]]), m), /Detours license missing/);
    console.log('Source SelfTest PASS: 23 rejection cases and one byte-exact resource receipt');
}

function thirdPartySelfTest(pinned, files, receipts, external, runValidation) {
    const cases = [
        [(m) => { m.source_commit = '0'.repeat(40); }, /unreviewed MinHook identity/],
        [(m) => m.entries.pop(), /MinHook coverage changed/],
        [(m) => { m.entries[1] = structuredClone(m.entries[0]); }, /duplicate source/],
        [(m) => { m.entries[0].destination = 'src/../escape'; }, /unsafe path/],
        [(m) => { m.entries[0].notice = ''; }, /missing disposition/],
        [(m, f) => f.delete(m.license_destination), /missing MinHook local file/],
        [(m, f) => f.set(m.license_destination, Buffer.from('changed')), /retained MinHook bytes changed/],
    ];
    for (const [mutate, expected] of cases) {
        const m = structuredClone(pinned);
        const f = new Map(files);
        mutate(m, f);
        assert.throws(() => thirdParty(m, f), expected);
    }
    const position = receipts.files.findIndex((item) => external.has(item.source));
    const changed = structuredClone(receipts);
    Object.assign(changed.files[position], { source: null, source_blob: null, disposition: 'authored' });
    assert.throws(() => runValidation(changed), /authored receipt bypasses/);
    changed.files.splice(position, 1);
    assert.throws(() => runValidation(changed), /unreceipted local import|missing third-party receipt/);
    console.log('Third-party SelfTest PASS: 9 rejection cases; 14 MinHook source decisions');
}

function inside(root, candidate) {
    const name = path.relative(root, candidate);
    return !path.isAbsolute(name) && name !== '..' && !name.startsWith('..' + path.sep);
}

function* sources(root) {
    for (const entry of fs.readdirSync(root, { withFileTypes: true })) {
        const name = path.join(root, entry.name);
        if (entry.isDirectory()) yield* sources(name);
        else if (entry.isFile() || entry.isSymbolicLink()) yield name;
    }
}

function main() {
    const { values } = parseArgs({ options: {
        root: { type: 'string', default: path.resolve(__dirname, '..') },
        'source-repository': { type: 'string' }, 'third-party-repository': { type: 'string' },
        'self-test': { type: 'boolean' },
    } });
    const root = fs.realpathSync(values.root);
    const folder = path.join(root, 'docs/etc/import');
    const read = (name) => fs.readFileSync(path.join(folder, name), 'utf8').replace(/^\ufeff/, '');
    const json = (name) => JSON.parse(read(name));
    const exists = (name) => fs.existsSync(path.join(folder, name));
    const manifest = json('source-manifest.json');
    const abi = json('abi-decisions.json');
    const inventory = read('source-inventory.tsv').replaceAll('\r\n', '\n');
    const receipts = exists('import-receipts.json') ? json('import-receipts.json') : { schema: 1, files: [] };
    const candidates = new Set(manifest.entries.map((item) => item.destination).filter((name) => name !== null));
    for (const receipt of receipts.files) candidates.add(receipt.path);
    const sourceRoot = path.join(root, 'src');
    const sourceStat = fs.lstatSync(sourceRoot, { throwIfNoEntry: false });
    assert(!sourceStat?.isSymbolicLink(), 'symlink source root');
    if (sourceStat?.isDirectory()) {
        for (const name of sources(sourceRoot)) candidates.add(path.relative(root, name).split(path.sep).join('/'));
    }
    const files = new Map();
    for (const name of candidates) {
        const candidate = path.join(root, safePath(name));
        if (!fs.existsSync(candidate)) continue;
        assert(inside(root, fs.realpathSync(candidate)), 'import escapes root via reparse/symlink');
        if (fs.statSync(candidate).isFile()) files.set(name, fs.readFileSync(candidate));
    }
    const pinned = exists('minhook-manifest.json') ? json('minhook-manifest.json') : null;
    const external = pinned ? thirdParty(pinned, files) : new Map();
    const check = (r) => validate(manifest, inventory, abi, r, files, external);
    const [decisions, includes, imports] = check(receipts);
    console.log(`Source manifest PASS: ${decisions} decisions / ${includes} includes / ${imports} local imports`);
    if (values['self-test']) {
        selfTest(manifest, inventory, abi, files);
        if (pinned) thirdPartySelfTest(pinned, files, receipts, external, check);
    }
    if (values['source-repository']) checkSource(manifest, values['source-repository']);
    if (values['third-party-repository']) {
        assert(pinned, 'no third-party manifest');
        checkSource(pinned, values['third-party-repository'], 'minhook/');
    }
}

try {
    main();
} catch (error) {
    console.error('Source manifest FAIL:', error.message);
    process.exitCode = 1;
}

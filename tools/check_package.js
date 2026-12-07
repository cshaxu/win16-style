const assert = require('node:assert/strict');
const { spawnSync, execFileSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { inflateSync } = require('node:zlib');
const { PeImage, machines, systemCrt } = require('./pe_image');

const hash = (bytes) => createHash('sha256').update(bytes).digest('hex');
const readText = (name) => fs.readFileSync(name, 'utf8');
const align4 = (value) => Math.ceil(value / 4) * 4;

// libuv does not expose all Windows reparse attributes in lstat. CMD's built-in
// directory filter reports that attribute, and its command text is constant.
function reparseEntries(directory) {
    if (process.platform !== 'win32') return new Set();
    const cmd = path.join(process.env.SystemRoot, 'System32', 'cmd.exe');
    const result = spawnSync(cmd, ['/d', '/u', '/c', 'dir /b /a:l'], { cwd: directory, windowsHide: true, timeout: 10000 });
    if (result.error) throw result.error;
    assert(result.status === 0 || (result.status === 1 && !result.stdout.length), 'cannot query Windows reparse points');
    return new Set(result.stdout.toString('utf16le').toLowerCase().split(/\r?\n/).filter(Boolean));
}

function verifyLayout(packagePath, names) {
    const status = fs.lstatSync(packagePath);
    assert(status.isDirectory() && !status.isSymbolicLink(), 'package root must be an ordinary directory');
    assert(!reparseEntries(path.dirname(packagePath)).has(path.basename(packagePath).toLowerCase()), 'package root is a reparse point');
    const allowedDirectories = new Set();
    for (const name of names) {
        for (let parent = path.posix.dirname(name); parent !== '.'; parent = path.posix.dirname(parent)) {
            allowedDirectories.add(parent);
        }
    }
    const actual = new Set();
    function visit(directory, prefix = '') {
        const entries = fs.readdirSync(directory, { withFileTypes: true });
        const reparse = reparseEntries(directory);
        for (const entry of entries) {
            const name = prefix + entry.name;
            assert(!entry.isSymbolicLink() && !reparse.has(entry.name.toLowerCase()), 'reparse point in package: ' + name);
            if (entry.isDirectory()) {
                assert(allowedDirectories.has(name), 'unexpected package directory: ' + name);
                visit(path.join(directory, entry.name), name + '/');
            } else {
                assert(entry.isFile(), 'non-regular package file: ' + name);
                actual.add(name);
            }
        }
    }
    visit(packagePath);
    assert.deepEqual(actual, names, 'package file mismatch');
}

function versionBlock(bytes, offset, limit) {
    assert(offset + 6 <= limit, 'truncated version block');
    const end = offset + bytes.readUInt16LE(offset);
    const length = bytes.readUInt16LE(offset + 2);
    const type = bytes.readUInt16LE(offset + 4);
    assert(end <= limit && end > offset + 6 && (type === 0 || type === 1), 'invalid version block');
    let keyEnd = offset + 6;
    while (keyEnd + 2 <= end && bytes.readUInt16LE(keyEnd)) keyEnd += 2;
    assert(keyEnd + 2 <= end, 'unterminated version key');
    const start = align4(keyEnd + 2);
    const valueEnd = length ? start + (type === 1 ? length * 2 : length) : keyEnd + 2;
    assert(valueEnd <= end, 'invalid version value');
    return {
        key: bytes.toString('utf16le', offset + 6, keyEnd),
        value: length ? bytes.subarray(start, valueEnd) : Buffer.alloc(0),
        end, children: align4(valueEnd),
    };
}

function verifyVersion(image, task) {
    const bytes = image.resource(16, 1);
    const root = versionBlock(bytes, 0, bytes.length);
    assert.equal(root.key, 'VS_VERSION_INFO');
    assert(root.value.length >= 52 && root.value.readUInt32LE(0) === 0xfeef04bd, 'missing fixed version data');
    assert.deepEqual([8, 12, 16, 20].map((offset) => root.value.readUInt32LE(offset)), [task, 0, task, 0], 'fixed version mismatch');
    function child(parent, key) {
        for (let offset = parent.children; offset + 6 <= parent.end;) {
            const block = versionBlock(bytes, offset, parent.end);
            if (block.key === key) return block;
            offset = align4(block.end);
        }
        throw new Error('missing version key: ' + key);
    }
    const strings = child(child(root, 'StringFileInfo'), '040904b0');
    const value = (name) => child(strings, name).value.toString('utf16le').replace(/\0+$/, '');
    assert.equal(value('FileVersion'), 'M0 T' + task);
    assert.equal(value('ProductVersion'), `0.${task}.0.0`);
}

function verifyTheme(name, raw) {
    if (name.endsWith('.theme')) {
        assert(raw.every((byte) => byte < 128), 'theme descriptor must be ASCII');
        const sections = new Map();
        let section;
        for (const source of raw.toString('ascii').split(/\r?\n/)) {
            const line = source.trim();
            if (!line || /^[#;]/.test(line)) continue;
            const header = /^\[([^\]]+)\]$/.exec(line);
            if (header) {
                assert(!sections.has(header[1]), 'duplicate theme descriptor section: ' + header[1]);
                sections.set(header[1], section = new Map());
                continue;
            }
            const option = /^([^=:]+)[=:](.*)$/.exec(line);
            assert(section && option, 'invalid theme descriptor line: ' + line);
            const key = option[1].trim().toLowerCase();
            assert(!section.has(key), 'duplicate theme descriptor option: ' + key);
            section.set(key, option[2].trim());
        }
        assert.deepEqual(sections.get('VisualStyles'), new Map([
            ['path', path.posix.basename(name, '.theme') + '.msstyles'],
            ['colorstyle', 'NormalColor'], ['size', 'NormalSize'],
        ]), 'theme descriptor visual style differs');
        assert(sections.get('Theme')?.get('displayname'), 'missing theme display name');
        return;
    }
    const image = new PeImage(raw);
    assert(image.dll && image.entry === 0, 'theme must be a resource-only DLL');
    const exports = image.directory(0);
    const imports = image.directory(1);
    const resources = image.directory(2);
    assert(resources.rva && resources.size, 'missing theme resources');
    if (exports.rva) {
        const entry = image.mapped(exports.rva, 40);
        assert(!raw.readUInt32LE(entry + 20) && !raw.readUInt32LE(entry + 24), 'theme exports executable code');
    }
    if (imports.rva) {
        const entry = image.mapped(imports.rva, 20);
        assert(!raw.subarray(entry, entry + 20).some(Boolean), 'theme imports executable code');
    }
    assert(raw.includes(Buffer.from('PACKTHEM_VERSION', 'utf16le')), 'missing theme version resource name');
}

function crc32(bytes) {
    let crc = 0xffffffff;
    for (const byte of bytes) {
        crc ^= byte;
        for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
    }
    return (crc ^ 0xffffffff) >>> 0;
}

function pngPixels(data, width, height) {
    assert.equal(data.subarray(0, 8).toString('hex'), '89504e470d0a1a0a', 'invalid PNG signature');
    assert(data.readUInt32BE(8) === 13 && data.toString('ascii', 12, 16) === 'IHDR' &&
        data.readUInt32BE(16) === width && data.readUInt32BE(20) === height &&
        data.subarray(24, 29).equals(Buffer.from([8, 2, 0, 0, 0])), 'unexpected PNG image format');
    const chunks = [];
    let ended = false;
    for (let offset = 8; offset < data.length;) {
        const length = data.readUInt32BE(offset);
        const kind = data.toString('ascii', offset + 4, offset + 8);
        const end = offset + 8 + length;
        assert(end + 4 <= data.length && data.readUInt32BE(end) === crc32(data.subarray(offset + 4, end)), 'invalid PNG chunk');
        if (kind === 'IDAT') chunks.push(data.subarray(offset + 8, end));
        offset = end + 4;
        if (kind === 'IEND') {
            assert(length === 0 && offset === data.length, 'trailing PNG data');
            ended = true;
            break;
        }
    }
    assert(ended, 'PNG lacks IEND');
    const packed = Buffer.concat(chunks);
    const stride = width * 3;
    const size = (stride + 1) * height;
    const { buffer, engine } = inflateSync(packed, { maxOutputLength: size + 1, info: true });
    assert(buffer.length === size && engine.bytesWritten === packed.length, 'invalid PNG pixel data length');
    const result = Buffer.alloc(stride * height);
    for (let y = 0; y < height; y++) {
        const offset = y * (stride + 1);
        const filter = buffer[offset];
        assert(filter <= 4, 'unknown PNG filter');
        for (let x = 0; x < stride; x++) {
            const i = y * stride + x;
            const left = x >= 3 ? result[i - 3] : 0;
            const up = y ? result[i - stride] : 0;
            const corner = y && x >= 3 ? result[i - stride - 3] : 0;
            let predictor = [0, left, up, (left + up) >>> 1][filter];
            if (filter === 4) {
                const estimate = left + up - corner;
                predictor = [left, up, corner].reduce((best, value) =>
                    Math.abs(estimate - value) < Math.abs(estimate - best) ? value : best);
            }
            result[i] = (buffer[offset + 1 + x] + predictor) & 255;
        }
    }
    return result;
}

function glyphTables(root) {
    const tables = new Map();
    for (const header of ['frame_buttons', 'control_glyphs', 'combo_glyph', 'menu_glyphs', 'scroll_glyphs']) {
        const text = readText(path.join(root, 'src/lib-win32-style/appearance/win3x/resources', header + '.h'));
        const arrays = [...text.matchAll(/static const char\s+(\w+)[^=]*=\s*\{([\s\S]*?)\r?\n\};/g)];
        assert(arrays.length, 'missing resource tables: ' + header);
        for (const [, symbol, body] of arrays) {
            const rows = [...body.matchAll(/"([0-3]+)"/g)].map((match) => match[1]);
            assert(rows.length && !tables.has(symbol), 'invalid resource table: ' + symbol);
            tables.set(symbol, rows);
        }
    }
    assert.equal(tables.size, 18, 'incomplete original resource atlas');
    return tables;
}

function verifyThemeArt(theme, tables) {
    const normal = [0, 255, 128, 192];
    const pressed = [255, 0, 192, 128];
    let images = 0;
    const image = (id, rows, palette = normal) => {
        const expected = Buffer.from(rows.flatMap((row) => [...row].flatMap((value) => Array(3).fill(palette[Number(value)]))));
        assert(pngPixels(theme.resource('IMAGE', id), rows[0].length, rows.length).equals(expected), 'different original IMAGE:' + id);
        images++;
    };
    const frame = tables.get('frame_buttons');
    for (let i = 0; i < 6; i++) image(501 + i, frame.slice(18 * i, 18 * (i + 1)));
    const system = tables.get('system_menu_bitmap');
    for (const [i, ids] of [[0, [507, 508]], [1, ['CLASSIC_CHILD_SYSTEM', 'CLASSIC_CHILD_SYSTEM_PRESSED']]]) {
        const rows = system.map((row) => row.slice(18 * i, 18 * (i + 1)));
        image(ids[0], rows);
        image(ids[1], rows, pressed);
    }
    image(511, tables.get('menu_check'));
    image(512, tables.get('menu_arrow'));
    const checks = tables.get('control_checks');
    for (let i = 0; i < 12; i++) {
        const top = Math.floor(i / 4) * 13;
        const left = i % 4 * 14;
        image(513 + i, checks.slice(top, top + 13).map((row) => row.slice(left, left + 14)));
    }
    const combo = Buffer.from(tables.get('combo_arrow').map((row) =>
        [...row].reduce((bits, value, x) => bits | (Number(value === '0') << x), 0)));
    assert(theme.resource(10, 'CLASSIC_COMBO_ARROW').equals(Buffer.concat([Buffer.from('CAR\x01'), combo])), 'different combo arrow');
    const arrows = theme.resource(10, 'CLASSIC_SCROLL_ARROWS');
    assert(arrows.subarray(0, 5).equals(Buffer.from('SAR\x01\x01')) && arrows.length === 5 + 12 * 73, 'invalid scroll arrow atlas');
    let index = 0;
    for (const state of ['', 'd', 'i']) {
        for (const stem of ['uparrow', 'dnarrow', 'lfarrow', 'rgarrow']) {
            const suffix = stem + state;
            const expected = tables.get('scroll_' + suffix).join('');
            const start = 5 + index++ * 73;
            const packed = arrows.subarray(start, start + 73);
            const actual = Array.from({ length: 17 * 17 }, (_, pixel) => (packed[pixel >>> 2] >>> (2 * (pixel % 4))) & 3).join('');
            assert(actual === expected && packed[72] <= 3, 'different scroll arrow: ' + suffix);
        }
    }
    return [images, index + 1];
}

function verifyRuntimeSymbols(file, tree, arch, standalone) {
    const reader = /^CMAKE_NM:FILEPATH=(.+)$/m.exec(readText(path.join(tree, 'CMakeCache.txt')))?.[1].trim();
    assert(reader, 'missing build symbol reader for ' + tree);
    const output = execFileSync(reader, ['--defined-only', file], { encoding: 'utf8', timeout: 30000, windowsHide: true });
    const symbols = new Set(output.split(/\r?\n/).filter((line) => line.trim()).map((line) => {
        let symbol = line.trim().split(/\s+/).at(-1);
        if (arch === 'x86') symbol = symbol.replace(/^_/, '').replace(/@[0-9]+$/, '');
        return symbol.split('.')[0];
    }));
    for (const symbol of ['classic_theme_read', 'classic_theme_open_folder']) {
        assert(symbols.has(symbol), `missing external theme loader in ${file}: ${symbol}`);
    }
    const retired = [...standalone, 'classic_theme_open_packaged', 'legacy_common_control_profiles', 'legacy_profile',
        'open_embedded', 'open_legacy_packaged', 'open_frame_profile', 'compatibility_dialog_policy', 'classic_sources',
        'win16_style_measure', 'win2k_caption_system_buttons', 'win2k_caption_render', 'win16_style_tab_supported',
        'win2k_tab_supported', 'win16_style_tab_paint', 'win2k_tab_paint'];
    if (/\.exe$/i.test(file)) retired.push('style_caption_render', 'style_caption_button_paint');
    assert(!retired.some((symbol) => symbols.has(symbol)),
        `retired implementation linked into ${file}: ${retired.filter((symbol) => symbols.has(symbol)).join(', ')}`);
}

function runtimeExports(root, arch, standalone) {
    const bits = arch === 'x86' ? 32 : 64;
    const exports = new Set();
    for (const definition of ['ntwshk-dll/ntwshk.def', `ntw16s-dll/ntw16s${bits}.def`, 'ntw2ks-dll/ntw2ks.def']) {
        for (const line of readText(path.join(root, 'src', definition)).split(/\r?\n/)) {
            if (line.startsWith('    ') && !line.includes('NONAME')) exports.add(line.trim().split(/[\s=]/)[0]);
        }
    }
    for (const name of standalone) assert(exports.delete(name), 'unknown standalone export in contract: ' + name);
    if (arch === 'x64') exports.add('process_hook_unwind_handler');
    return exports;
}

function main() {
    const { values, positionals } = parseArgs({ allowPositionals: true, options: {
        'source-root': { type: 'string', default: path.resolve(__dirname, '..') },
        'built-root': { type: 'string' }, task: { type: 'string' },
    } });
    assert(positionals.length === 1 && /^\d+$/.test(values.task ?? ''), 'expected a package directory and --task');
    const task = Number(values.task);
    assert(Number.isSafeInteger(task) && task > 0, 'invalid task version');
    const packagePath = path.resolve(positionals[0]);
    const root = fs.realpathSync(values['source-root']);
    const built = values['built-root'];
    const contract = JSON.parse(readText(path.join(root, 'docs/etc/product-contract.json')));
    const expected = new Map(contract.components.flatMap((component) =>
        component.artifacts.map((artifact) => [artifact.name, artifact.architecture])));
    assert.deepEqual(expected, new Map([['run16s.exe', 'x64'], ['ntwshk32.dll', 'x86'], ['ntwshk64.dll', 'x64']]));
    const themes = new Set(contract.themes);
    assert.deepEqual(themes, new Set(['Win16/Win16.theme', 'Win16/Win16.msstyles', 'Win2K/Win2K.theme', 'Win2K/Win2K.msstyles']));
    verifyLayout(packagePath, new Set([...expected.keys(), ...themes]));
    const license = fs.readFileSync(path.join(root, 'LICENSE'));
    const minhook = fs.readFileSync(path.join(root, 'src/lib-win32/process-hook/minhook/LICENSE.txt'));
    const provenance = fs.readFileSync(path.join(root, 'src/ntw16s-dll/resources.md'));
    const tables = glyphTables(root);
    const standalone = new Set(contract.standalone_only_exports);
    const artifacts = {};
    for (const [name, arch] of expected) {
        const file = path.join(packagePath, name);
        const raw = fs.readFileSync(file);
        const image = new PeImage(raw);
        assert.equal(image.machine, machines[arch], 'package PE machine mismatch: ' + name);
        verifyVersion(image, task);
        assert(raw.includes(license), 'project license missing from ' + name);
        for (const [symbol, rows] of tables) {
            assert(!raw.includes(Buffer.from(rows.join('\0') + '\0', 'ascii')), `original resource table linked into ${name}:${symbol}`);
        }
        let imports = image.imports();
        if (name.endsWith('.dll')) {
            assert(image.dll && raw.includes(minhook) && raw.includes(provenance), 'missing runtime DLL flag or resource notices: ' + name);
            const { named, live } = image.exports();
            assert.deepEqual(new Set(named.keys()), runtimeExports(root, arch, standalone), 'unexpected runtime exports: ' + name);
            const ordinals = new Set(named.values());
            assert.deepEqual(new Set([...live].filter((ordinal) => !ordinals.has(ordinal))), new Set([1]), 'missing or unexpected anonymous runtime export');
            assert.deepEqual(new Set(imports.filter((item) => !systemCrt(item)).map((item) => item.toLowerCase())),
                new Set(['activeds.dll', 'advapi32.dll', 'comctl32.dll', 'comdlg32.dll', 'dwmapi.dll', 'gdi32.dll',
                    'kernel32.dll', 'msimg32.dll', 'ole32.dll', 'oleaut32.dll', 'shcore.dll', 'shell32.dll',
                    'user32.dll', 'uxtheme.dll', 'winspool.drv']), 'unexpected runtime imports: ' + name);
        } else {
            assert(!image.dll && image.subsystem === 3 && !image.directory(0).rva && !image.directory(13).rva,
                'unexpected launcher subsystem, export or delay import');
            imports = imports.map((item) => item.toLowerCase());
            assert.deepEqual(new Set(imports.filter((item) => !systemCrt(item))),
                new Set(['kernel32.dll', 'user32.dll', 'shell32.dll', 'ole32.dll', 'advapi32.dll', 'ntwshk64.dll']),
                'unexpected launcher imports');
        }
        const sha256 = hash(raw);
        if (built) {
            assert.equal(hash(fs.readFileSync(path.join(built, arch, name))), sha256, 'mixed build: ' + name);
            verifyRuntimeSymbols(file, path.join(built, arch), arch, standalone);
        }
        artifacts[name] = { architecture: arch, version: 'M0 T' + task, sha256, imports };
    }
    const theme_artifacts = {};
    for (const name of [...themes].sort()) {
        const raw = fs.readFileSync(path.join(packagePath, name));
        verifyTheme(name, raw);
        theme_artifacts[name] = hash(raw);
        if (built) assert.equal(hash(fs.readFileSync(path.join(built, 'x64', name))), theme_artifacts[name], 'mixed theme build: ' + name);
    }
    const theme = new PeImage(fs.readFileSync(path.join(packagePath, 'Win16/Win16.msstyles')));
    const [original_theme_images, original_theme_masks] = verifyThemeArt(theme, tables);
    console.log(JSON.stringify({
        status: 'PACKAGE PASS', artifacts, theme_artifacts, original_theme_images, original_theme_masks,
        original_resource_tables_per_ntwshk_dll: 0, original_resource_tables_in_launcher: 0,
    }, null, 2));
}

try {
    main();
} catch (error) {
    console.error('Package FAIL:', error.message);
    process.exitCode = 1;
}

const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const widths = [32, 64];
const themes = ['Win16', 'Win2K'];
const rowsWith = (text, prefix) => text.split(/\r?\n/).filter((line) => line.startsWith(prefix));

function invoke(executable, args, timeout = 16000, inherited = false) {
    const result = spawnSync(executable, args, { timeout, windowsHide: true, encoding: 'utf8',
        stdio: inherited ? 'inherit' : 'pipe' });
    if (result.error) throw result.error;
    return result;
}

function requireResult(result, ok, context) {
    assert(ok, `${context}: exit=${result.status}\n${result.stdout}\n${result.stderr}`);
}

function verify(packagePath, driver, edit, targets, printers, root) {
    const launcher = path.join(root, 'run16s.exe');
    for (const name of ['run16s.exe', 'ntwshk32.dll', 'ntwshk64.dll']) {
        fs.copyFileSync(path.join(packagePath, name), path.join(root, name));
    }
    const copyTheme = (source, stock, folder) => fs.cpSync(path.join(source, stock), path.join(root, folder), { recursive: true });
    for (const theme of themes) copyTheme(packagePath, theme, theme);
    const setPolicy = (folder, theme, record, values) => {
        const file = path.join(root, folder, theme + '.msstyles');
        const result = invoke(edit, [file, String(record), Buffer.from(values).toString('hex')]);
        requireResult(result, result.status === 0, 'edit ' + file);
    };
    const run = (folder, target, args) => invoke(driver, ['--direct', launcher, folder, target, ...args]);
    const settings = [
        ['Mixed Classic', 'Win16', [1, 2, 0, 0], [
            ['open', 'explorer-themed', 'COM_EXPLORER_LAYOUT bridged=1'], ['folder', 'native', 'COM_FOLDER_LAYOUT tree=0'],
        ]],
        ['Mixed 2000', 'Win2K', [2, 1, 1, 1], [
            ['open', 'legacy-themed', 'COM_LEGACY_SELECTED_FRAME selected=1'], ['folder', null, 'COM_FOLDER_LAYOUT tree=1'],
        ]],
        ['Native Files', 'Win2K', [2, 0, 1, 2], [
            ['open', 'native', 'old=0'], ['folder', null, 'COM_FOLDER_LAYOUT tree=1'],
        ]],
    ];
    const printCases = [
        [['--print-ex-default'], 'settings=1 dc=0 pass=1'],
        [['--print-ex-policy', '1'], 'expected=1 observed=1'],
        [['--print-ex-frame'], 'attached=1 result=00000000 action=0'],
    ];
    for (const [folder, stock, declaration, checks] of settings) {
        copyTheme(packagePath, stock, folder);
        setPolicy(folder, stock, 9, declaration);
        for (const [i, bits] of widths.entries()) {
            for (const [operation, option, marker] of checks) {
                const args = [operation, 'cancel'];
                if (option) args.push(option);
                const result = run(folder, targets[i], args);
                requireResult(result, result.status === 0 && result.stdout.includes(marker) && result.stdout.includes('hr=800704c7'),
                    `${folder} ${bits} ${operation}`);
                console.log(`DIALOG POLICY bits=${bits} theme=${folder} operation=${operation} ${marker}`);
            }
            const expected = declaration[3];
            const [args, marker] = printCases[expected];
            const result = run(folder, printers[i], args);
            if (result.status === 77 && result.stdout.includes('SKIP no_default_printer')) {
                console.log(`DIALOG POLICY PRINT SKIP bits=${bits} theme=${folder} no_default_printer`);
                continue;
            }
            requireResult(result, result.status === 0 && result.stdout.includes(marker), `${folder} ${bits} print`);
            console.log(`DIALOG POLICY PRINT bits=${bits} theme=${folder} mode=${expected} ANSI and Unicode`);
        }
    }
    const stockSettings = [
        ['Native Color and Find', [1, 3, 1], '--color-native-policy', '--find-native-policy'],
        ['Native Font', [3, 1, 3], '--font-native-policy', '--find-frame'],
    ];
    const fontClients = new Map();
    for (const [folder, declaration, common, findMode] of stockSettings) {
        copyTheme(packagePath, 'Win2K', folder);
        setPolicy(folder, 'Win2K', 21, declaration);
        for (const [i, bits] of widths.entries()) {
            for (const mode of [common, findMode]) {
                const result = run(folder, printers[i], [mode]);
                const lines = rowsWith(result.stdout, mode === common ? 'WIN2K COMMON bits=' : 'WIN2K FIND bits=');
                requireResult(result, result.status === 0 && lines.length === 4, `${folder} ${bits} ${mode}`);
                if (mode === common) {
                    const geometry = rowsWith(result.stdout, 'WIN2K COMMON GEOMETRY ').map((line) => line.split(/\s+/)[3]);
                    assert.equal(geometry.length, lines.length, 'missing common dialog geometry');
                    fontClients.set(`${bits}:${declaration[1]}`, geometry.filter((_, j) => lines[j].includes(' font=1 ')));
                }
                console.log(`DIALOG STOCK POLICY bits=${bits} theme=${folder} ${mode} ANSI and Unicode`);
            }
        }
    }
    for (const bits of widths) {
        const native = fontClients.get(`${bits}:1`);
        const observed = fontClients.get(`${bits}:3`);
        assert(native.length === 2 && observed.length === 2 && native.every((value, i) => value !== observed[i]),
            `${bits} font route client dimensions: plain=${native} observed=${observed}`);
        console.log(`DIALOG FONT CLIENT bits=${bits} plain=${native} observed=${observed}`);
    }

    // Keep Color and Font native and vary only the Find byte.
    for (const stock of themes) {
        for (const [route, label] of [[1, 'native'], [2, 'owner'], [3, 'compact']]) {
            const folder = `${stock} Find ${label}`;
            copyTheme(root, stock, folder);
            setPolicy(folder, stock, 21, [1, 1, route]);
            for (const [i, bits] of widths.entries()) {
                const result = run(folder, printers[i], ['--find-route-probe']);
                const rows = rowsWith(result.stdout, 'FIND ROUTE ');
                requireResult(result, result.status === 0 && rows.length === 4, `${folder} ${bits}`);
                const full = Number(route !== 1 && stock === 'Win16');
                const observed = Number(route !== 1 && stock === 'Win2K');
                let compactChecked = 0;
                for (const [j, [ansi, replace]] of [[0, 0], [0, 1], [1, 0], [1, 1]].entries()) {
                    const compact = Number(route === 3 && rows[j].includes(' wrap_hidden=1 ') && !replace);
                    const marker = `FIND ROUTE ansi=${ansi} replace=${replace} full=${full} observed=${observed} compact=${compact} `;
                    assert(rows[j].startsWith(marker), `${folder} ${bits}: expected ${marker} in ${rows[j]}`);
                    compactChecked += compact;
                }
                console.log(`DIALOG FIND ROUTES bits=${bits} theme=${folder} requests=4 compact=${compactChecked}`);
            }
        }
    }
}

function main(args) {
    if (args[0] === '--worker') {
        assert.equal(args.length, 9, 'invalid worker arguments');
        const [, root, ...paths] = args;
        const [packagePath, driver, edit, x86, x64, printX86, printX64] = paths.map((name) => path.resolve(name));
        verify(packagePath, driver, edit, [x86, x64], [printX86, printX64], root);
        return;
    }
    assert.equal(args.length, 7, 'expected package, driver, resource editor and both widths of file and print targets');
    const base = fs.realpathSync(process.env.WIN16STYLE_CAPTURE_DIR ?? os.tmpdir());
    const temporary = fs.mkdtempSync(path.join(base, 'style-dialog-policy-'));
    try {
        const result = invoke(process.execPath, [__filename, '--worker', temporary, ...args], 155000, true);
        assert.equal(result.status, 0, 'dialog policy worker failed');
    } finally {
        assert.equal(path.dirname(temporary), base);
        fs.rmSync(temporary, { recursive: true, force: true });
    }
    console.log('DIALOG POLICY PASS');
}

try {
    main(process.argv.slice(2));
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}

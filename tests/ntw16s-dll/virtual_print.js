const { spawnSync } = require('node:child_process');
const { mkdtempSync, realpathSync, rmSync, statSync } = require('node:fs');
const { isAbsolute, join, relative, resolve, sep } = require('node:path');
const { performance } = require('node:perf_hooks');
const { setTimeout: delay } = require('node:timers/promises');
const { parseArgs } = require('node:util');

const file = (path) => statSync(path, { throwIfNoEntry: false })?.isFile();
const command = (exe, args, timeout) => spawnSync(exe, args, { timeout, encoding: 'utf8', windowsHide: true });
const required = ['driver', 'launcher', 'target32', 'target64', 'pdfinfo', 'scratch'];

function parse() {
    const options = Object.fromEntries(required.map((key) => [key, { type: 'string' }]));
    options.arch = { type: 'string', default: 'all' };
    options.native = { type: 'boolean' };
    options.unfile = { type: 'boolean' };
    const { values } = parseArgs({ options });
    if (required.some((key) => !values[key]) || !['32', '64', 'all'].includes(values.arch)) {
        throw new Error('driver, launcher, target32, target64, pdfinfo, scratch and a valid architecture are required');
    }
    values.scratch = realpathSync(values.scratch);
    const build = realpathSync(resolve(__dirname, '../../build'));
    const local = relative(build, values.scratch);
    if (!statSync(values.scratch).isDirectory() || isAbsolute(local) || local === '..' || local.startsWith('..' + sep)) {
        throw new Error('scratch must be an existing directory under this checkout build/');
    }
    return values;
}

async function verifyPages(pdfinfo, output) {
    const deadline = performance.now() + 10000;
    let pages;
    while (performance.now() < deadline) {
        if (file(output)) {
            const result = command(pdfinfo, [output], 5000);
            if (result.error) throw result.error;
            pages = /^Pages:[ \t]*(\d+)[ \t]*\r?$/m.exec(result.stdout)?.[1];
            if (result.status === 0 && pages) {
                if (Number(pages) !== 3) throw new Error('pages=' + pages);
                return;
            }
        }
        await delay(200);
    }
    throw new Error(file(output) ? 'pages=' + (pages ?? 'unknown') : 'output_missing');
}

async function run(args) {
    if (!file(args.pdfinfo)) {
        console.log('VIRTUAL_PRINT_SKIP pdfinfo_unavailable');
        return 77;
    }
    for (const key of ['driver', 'launcher', 'target32', 'target64']) {
        if (!file(args[key])) {
            console.error('missing executable: ' + args[key]);
            return 2;
        }
    }

    const root = mkdtempSync(join(args.scratch, 'virtual-print-'));
    try {
        for (const bits of args.arch === 'all' ? ['32', '64'] : [args.arch]) {
            for (const encoding of ['ansi', 'wide']) {
                for (const action of args.unfile ? ['unfile'] : ['print', 'apply']) {
                    const label = `${bits} ${encoding} ${action}`;
                    const output = join(root, label.replaceAll(' ', '-') + '.pdf');
                    const result = command(args.driver, ['--private', args.native ? '--direct' : args.launcher,
                        args['target' + bits], action, output, encoding], 45000);
                    if (result.status === 77 && result.stdout.includes('VIRTUAL_SKIP ')) {
                        console.log('VIRTUAL_PRINT_SKIP printer_unavailable_or_configuration_mismatch');
                        return 77;
                    }
                    const identity = /^VIRTUAL_RESULT bits=(\d+) ansi=(\d+) /m.exec(result.stdout ?? '');
                    const ansi = encoding === 'ansi' ? '1' : '0';
                    if (result.error || result.status !== 0 || identity?.[1] !== bits || identity[2] !== ansi ||
                        !result.stdout.includes('VIRTUAL_END page=1 text=1 endpage=1 enddoc=1') ||
                        (args.unfile && !result.stdout.includes('VIRTUAL_UNFILE port_match=1 flag_cleared=1'))) {
                        console.error('VIRTUAL_PRINT_FAIL', label, result.error ?? `exit=${result.status}`, result.stdout, result.stderr);
                        return 1;
                    }
                    try {
                        await verifyPages(args.pdfinfo, output);
                    } catch (error) {
                        console.error('VIRTUAL_PRINT_FAIL', label, error.message);
                        return 1;
                    }
                    console.log('VIRTUAL_PRINT_PASS', label, 'pages=3');
                }
            }
        }
        return 0;
    } finally {
        rmSync(root, { recursive: true, force: true });
    }
}

async function main() {
    let args;
    try {
        args = parse();
    } catch (error) {
        console.error(error.message);
        return 2;
    }
    return run(args);
}

main().then((code) => { process.exitCode = code; }, (error) => {
    console.error(error.message);
    process.exitCode = 1;
});

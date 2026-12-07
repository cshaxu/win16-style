const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const { randomUUID } = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { headlessRun, ownedCommand } = require('./headless_run');
const { systemExecutable } = require('./windows_paths');

function command(executable, args, env = process.env) {
    const child = spawnSync(executable, args, { env, timeout: 90000, encoding: 'utf8', windowsHide: true });
    if (child.error) throw child.error;
    return { code: child.status, output: child.stdout + child.stderr };
}

function main() {
    const { values } = parseArgs({ options: {
        package: { type: 'string' }, 'build-root': { type: 'string', default: 'build/.ninja' },
        'medium-token-owner-pid': { type: 'string' }, 'medium-only': { type: 'boolean' },
        elevated: { type: 'boolean' },
    } });
    const { elevated } = values;
    const mediumOnly = values['medium-only'];
    const owner = values['medium-token-owner-pid'];
    assert(values.package, 'expected --package');
    assert(elevated
        ? /^\d+$/.test(owner) && Number(owner) >= 1 && Number(owner) <= 0xffffffff
        : !mediumOnly && owner === undefined, 'elevated mode requires a valid --medium-token-owner-pid');
    const build = fs.realpathSync(values['build-root']);
    const x64 = (file) => path.join(build, 'x64', file);
    const token = command(systemExecutable('whoami.exe'), ['/groups', '/fo', 'csv', '/nh']);
    assert.equal(token.code, 0, token.output);
    const groups = [...token.output.matchAll(/"(S-1-[\d-]+)"/g)].map((match) => match[1]);
    const integrity = groups.find((sid) => sid.startsWith('S-1-16-'));
    assert(integrity, 'whoami did not report the token integrity SID');
    if (!groups.includes('S-1-5-32-544') || Number(integrity.split('-').at(-1)) < 12288) {
        console.log(`GLOBAL ${elevated ? 'ELEVATED' : 'HEADLESS'} SKIP: administrator token required`);
        return 77;
    }
    const supervisor = headlessRun();
    const driver = x64('dialog-test-driver.exe');
    const broker = x64('global-cross-origin.exe');
    const launcher = path.join(fs.realpathSync(values.package), 'run16s.exe');
    const failures = [];
    function checked(name, executable, args, markers, env) {
        if (elevated) console.log('BEGIN ' + name);
        const { code, output } = command(supervisor, ownedCommand(85, executable, args), env);
        process.stdout.write(output);
        const missing = markers.find((marker) => !output.includes(marker));
        if (code !== 0 || missing) {
            const detail = code !== 0 ? 'exit=' + code : 'missing=' + missing;
            if (!elevated) throw new Error(name + ' ' + detail);
            failures.push(name + ' ' + detail);
            console.log('FAIL ' + name + ' ' + detail);
        } else if (elevated) console.log('PASS ' + name);
    }
    function traces() {
        const { code, output } = command(path.join(process.env.SystemRoot, 'System32/logman.exe'), ['query', '-ets']);
        assert.equal(code, 0, 'ETW query failed: ' + output);
        return output.split(/\r?\n/).filter((line) => /^\s*Win16S-ETW-/.test(line));
    }
    const before = elevated ? traces() : [];
    for (const [arch, bits] of [['x86', 32], ['x64', 64]]) {
        const target = path.join(build, arch, 'global-propagation-probe.exe');
        const headless = [`HEADLESS ROOT bits=${bits} dll=1 child=1 child_exit=0`,
            'CROSS BROKER loaded=0 target_exit=0', 'DIALOG_DRIVER exit=0'];
        const ready = `HEADLESS READY bits=${bits} ready=1`;
        const privateArgs = ['--private', '--direct', broker, launcher, target];
        if (!elevated) {
            checked('headless-' + arch, driver, [...privateArgs, 'headless'],
                [...headless, `HEADLESS CHILD bits=${bits} dll=1`]);
            continue;
        }
        if (!mediumOnly) {
            checked('orphan-' + arch, path.join(build, arch, 'core-global-process-integration.exe'), [],
                ['GLOBAL ORPHAN before=0 start=0 after=4201 stop=0']);
            checked('headless-' + arch, driver, [...privateArgs, 'headless-event'], [ready, ...headless]);
        }
        const trace = path.join(__dirname, '../build/t21-s13/admin-etw', `medium-${arch}-${randomUUID().replaceAll('-', '')}.log`);
        fs.mkdirSync(path.dirname(trace), { recursive: true });
        const env = { ...process.env, WIN16S_TEST_HEADLESS_TRACE: trace };
        const medium = ['--low-private', '--direct', broker, launcher, target];
        const tail = ['--medium', owner];
        checked('medium-native-' + arch, driver, [...medium, 'native-control', ...tail],
            ['MEDIUM CREATE made=1 error=0', 'CROSS NATIVE loaded=0 target_exit=', 'DIALOG_DRIVER exit=0'], env);
        checked('medium-' + arch, driver, [...medium, 'headless-event', ...tail],
            ['MEDIUM CREATE made=1 error=0', ready, ...headless], env);
        console.log(fs.existsSync(trace) ? fs.readFileSync(trace, 'utf8') : 'MEDIUM TRACE ' + arch + ' unavailable');
        if (!mediumOnly) {
            const crash = ['--private', '--direct', x64('global-lifecycle.exe'), launcher, path.join(build, arch, 'global-e2e-target.exe')];
            checked('owner-crash-' + arch, driver, crash,
                ['GLOBAL LIFECYCLE PASS duplicate=10 crash=77 host_exit=1', 'DIALOG_DRIVER exit=0']);
            checked('host-crash-' + arch, driver, [...crash, 'host-crash'],
                ['GLOBAL HOST FAILURE PASS host=78 controller_exit=10 existing_alive=1', 'DIALOG_DRIVER exit=0']);
        }
    }
    if (elevated) {
        const added = traces().filter((line) => !before.includes(line));
        if (added.length) failures.push('New ETW session remains: ' + added.join(', '));
    }
    assert(!failures.length, failures.join('\n'));
    console.log(!elevated ? 'GLOBAL HEADLESS PASS widths=2' : mediumOnly
        ? 'GLOBAL ELEVATED MEDIUM PASS widths=2 traces_clean=1'
        : 'GLOBAL ELEVATED PASS widths=2 medium=2 crash=4 orphan=2 traces_clean=1');
    return 0;
}

try {
    process.exitCode = main();
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}

const { deepEqual, equal, notEqual, ok } = require('node:assert/strict');
const { execFile, spawnSync } = require('node:child_process');
const { mkdtempSync, readFileSync, realpathSync, rmSync } = require('node:fs');
const { join, resolve } = require('node:path');
const { test } = require('node:test');
const { promisify } = require('node:util');

const runner = resolve(__dirname, '../../tools/run_test.js');
const node = process.execPath;
const readResult = (path) => JSON.parse(readFileSync(path, 'utf8'));
const runAsync = promisify(execFile);

function ownedRoot(context) {
    const root = realpathSync(mkdtempSync(join(process.env.WIN16STYLE_CAPTURE_DIR, 'runner-')));
    context.after(() => rmSync(root, { recursive: true, force: true }));
    return root;
}

test('parallel commands receive different working directories', async (context) => {
    const root = ownedRoot(context);
    const code = 'console.log(JSON.stringify([process.cwd(), process.env.WIN16STYLE_CAPTURE_DIR]))';
    const args = [runner, '--name', 'fixture/shared', '--', node, '-e', code];
    const env = { ...process.env, WIN16STYLE_CAPTURE_DIR: root };
    const results = await Promise.all([runAsync(node, args, { env, timeout: 10000 }),
                                      runAsync(node, args, { env, timeout: 10000 })]);
    const paths = results.map(({ stdout }) => {
        const [cwd, capture] = JSON.parse(stdout);
        equal(cwd, capture);
        equal(resolve(cwd, '..'), root);
        equal(readResult(join(cwd, 'runner-result.json')).exit_code, 0);
        return cwd;
    });
    notEqual(...paths);
});

test('preserves empty arguments and exit 77', (context) => {
    const env = { ...process.env, WIN16STYLE_CAPTURE_DIR: ownedRoot(context) };
    const code = 'console.log(JSON.stringify(process.argv.slice(1))); process.exitCode = 77';
    const result = spawnSync(node, [runner, '--name', 'fixture/shared', '--', node, '-e', code,
                                    '--', '', 'two words'], { env, encoding: 'utf8', timeout: 10000 });
    equal(result.status, 77, result.stderr);
    deepEqual(JSON.parse(result.stdout), ['', 'two words']);
});

test('missing capture directory is rejected before child launch', () => {
    const env = { ...process.env };
    delete env.WIN16STYLE_CAPTURE_DIR;
    const result = spawnSync(node, [runner, '--name', 'fixture', '--', node, '-e',
                                    'console.log("must-not-run")'], { env, encoding: 'utf8', timeout: 10000 });
    equal(result.status, 2, result.stderr);
    ok(!result.stdout.includes('must-not-run'));
});

test('measure preserves failure and current directory', (context) => {
    const root = ownedRoot(context);
    const report = join(root, 'time.json');
    const code = 'console.log(process.cwd()); process.exitCode = 42';
    const result = spawnSync(node, [runner, '--measure', report, '--', node, '-e', code],
                             { cwd: root, encoding: 'utf8', timeout: 10000 });
    equal(result.status, 42, result.stderr);
    equal(result.stdout.trim(), root);
    const data = readResult(report);
    equal(data.exit_code, 42);
    ok(data.seconds > 0);
});

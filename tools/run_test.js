const { spawnSync } = require('node:child_process');
const { mkdtempSync, realpathSync, writeFileSync } = require('node:fs');
const { join } = require('node:path');
const { performance } = require('node:perf_hooks');

function main([mode, value, ...command]) {
    if (command[0] === '--') command.shift();
    if (!value || !command.length || !['--name', '--measure'].includes(mode)) {
        console.error('usage: run_test.js (--name NAME | --measure FILE) -- COMMAND [ARG ...]');
        return 2;
    }

    const env = { ...process.env };
    let cwd;
    let resultPath = value;
    if (mode === '--name') {
        if (/[^A-Za-z0-9_./-]/u.test(value) || value.split('/').includes('..')) {
            console.error('invalid test identity');
            return 2;
        }
        if (!env.WIN16STYLE_CAPTURE_DIR) {
            console.error('set WIN16STYLE_CAPTURE_DIR to an owned scratch directory');
            return 2;
        }
        const root = realpathSync(env.WIN16STYLE_CAPTURE_DIR);
        cwd = mkdtempSync(join(root, value.replaceAll('/', '-') + '-'));
        env.WIN16STYLE_CAPTURE_DIR = cwd;
        resultPath = join(cwd, 'runner-result.json');
    }

    const started = performance.now();
    const result = spawnSync(command[0], command.slice(1), { cwd, env, stdio: 'inherit' });
    if (result.error) console.error('test command could not start: ' + result.error.message);
    const exitCode = result.status ?? 2;
    const seconds = (performance.now() - started) / 1000;
    writeFileSync(resultPath, JSON.stringify({ seconds, exit_code: exitCode }) + '\n');
    return exitCode;
}

process.exitCode = main(process.argv.slice(2));

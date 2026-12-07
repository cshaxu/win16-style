const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const fs = require('node:fs');
const readline = require('node:readline');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { launchWorker, packageScratch, readJson, writeJson } = require('./package_worker');
const { assertRegularPath, descendants, reparseEntries } = require('./windows_paths');
const { headlessRun } = require('./headless_run');

const repo = path.resolve(__dirname, '..');
const arches = ['x86', 'x64'];
const sha = (name) => createHash('sha256').update(fs.readFileSync(name)).digest('hex');

function* sourcePaths(directory) {
    const here = path.join(repo, directory);
    const reparse = reparseEntries(here);
    for (const item of fs.readdirSync(here, { withFileTypes: true })) {
        const relative = path.join(directory, item.name);
        // This retired entry can still contain the owner's local, untracked draft.
        if (relative.split(path.sep).join('/') === 'tests/run16s-exe/theme_dialog_policy.py') continue;
        assert(!item.isSymbolicLink() && !reparse.has(item.name.toLowerCase()), 'source reparse point: ' + relative);
        if (item.isDirectory()) yield* sourcePaths(relative);
        else {
            assert(item.isFile(), 'unexpected source path type: ' + relative);
            yield relative;
        }
    }
}

function copySnapshot(clean) {
    const sources = ['CMakeLists.txt', 'LICENSE', 'README.md', 'AGENTS.md', 'CONTRIBUTING.md',
        '.gitignore', '.gitattributes', 'assets/README.md'];
    for (const name of sources) assertRegularPath(path.join(repo, name), false);
    for (const directory of ['src', 'tests', 'tools', 'docs']) {
        assertRegularPath(path.join(repo, directory));
        sources.push(...sourcePaths(directory));
    }
    const snapshot = [];
    for (const relative of sources) {
        assert(!/\.(cpp|cxx|cc)$/i.test(relative), 'pure C package cannot contain C++ sources: ' + relative);
        const original = path.join(repo, relative);
        const destination = path.join(clean, relative);
        fs.mkdirSync(path.dirname(destination), { recursive: true });
        fs.copyFileSync(original, destination, fs.constants.COPYFILE_EXCL);
        const sha256 = sha(destination);
        assert.equal(sha256, sha(original), 'snapshot copy changed: ' + relative);
        snapshot.push({ path: path.normalize(relative), sha256 });
    }
    return snapshot;
}

function run(cwd, exe, args, label, { timeout = 30000, capture = false, output, env } = {}) {
    const result = spawnSync(exe, args, { cwd, timeout, windowsHide: true, encoding: 'utf8', env,
        stdio: output === undefined ? (capture ? 'pipe' : 'inherit') : ['ignore', output, 'inherit'] });
    if (result.error) throw result.error;
    assert(result.status === 0, `${label} (exit ${result.status})${result.stderr ? ': ' + result.stderr.trim() : ''}`);
    return result.stdout;
}

function copyCandidate(tree, candidate, contract) {
    for (const component of contract.components) {
        for (const artifact of component.artifacts) {
            fs.copyFileSync(path.join(tree, artifact.architecture, artifact.name), path.join(candidate, artifact.name),
                fs.constants.COPYFILE_EXCL);
        }
    }
    for (const name of contract.themes) {
        const target = path.join(candidate, name);
        fs.mkdirSync(path.dirname(target), { recursive: true });
        fs.copyFileSync(path.join(tree, 'x64', name), target, fs.constants.COPYFILE_EXCL);
    }
}

async function auditDependencies(clean, tree, scratch, toolchains) {
    const accepted = [descendants(clean), ...toolchains.toolchains.map(({ compiler }) => descendants(path.dirname(path.dirname(compiler))))];
    const boundary = path.join(clean, 'tools/check_boundaries.cmake');
    for (const arch of arches) {
        const compiler = toolchains.toolchains.find((entry) => entry.architecture === arch).compiler;
        const nm = path.join(path.dirname(compiler), 'nm.exe');
        const folder = path.join(tree, arch);
        const processArchives = ['libprocess-global.a', 'libprocess-hook.a', 'libprocess-image.a', 'libwin32-handle.a'];
        const styleArchives = fs.readdirSync(folder, { withFileTypes: true })
            .filter((item) => item.isFile() && /^libstyle-.*\.a$/i.test(item.name) && item.name !== 'libstyle-subclass.a')
            .map((item) => item.name).sort();
        assert(styleArchives.length, 'no public style archives found: ' + arch);
        for (const [kind, archives] of [['process', processArchives], ['style', styleArchives]]) {
            run(clean, 'cmake.exe', [`-DBOUNDARY=${kind}`, '-DSELF_TEST=ON', `-DNM=${nm}`,
                `-DARCHIVES=${archives.map((name) => path.join(folder, name)).join(';')}`, '-P', boundary],
            `public ${kind} binary boundary gate failed: ${arch}`);
        }
        const trace = path.join(scratch, arch + '-ninja-deps.log');
        const output = fs.openSync(trace, 'w');
        try {
            run(clean, toolchains.ninja, ['-C', folder, '-t', 'deps'], 'dependency trace failed', { output });
        } finally {
            fs.closeSync(output);
        }
        const inputs = new Map();
        const lines = readline.createInterface({ input: fs.createReadStream(trace), crlfDelay: Infinity });
        for await (const line of lines) {
            if (!line.startsWith('    ')) continue;
            const dependency = line.trim();
            const key = dependency.toLowerCase();
            if (inputs.has(key)) continue;
            const resolved = path.resolve(folder, dependency);
            assert(accepted.some((root) => resolved.toLowerCase().startsWith(root)), 'foreign build input: ' + resolved);
            inputs.set(key, dependency);
        }
        fs.writeFileSync(path.join(scratch, arch + '-deps.txt'), [...inputs.values()].sort().join('\n') + '\n');
        fs.unlinkSync(trace);
    }
}

async function build(scratch, task) {
    const clean = path.join(scratch, 'clean-source');
    const candidate = path.join(scratch, 'candidate');
    assert(!fs.existsSync(clean) && !fs.existsSync(candidate), 'worker destination exists');
    fs.mkdirSync(clean);
    fs.mkdirSync(candidate);
    writeJson(path.join(scratch, 'snapshot.json'), copySnapshot(clean));
    const boundary = path.join(clean, 'tools/check_boundaries.cmake');
    for (const kind of ['process', 'style']) {
        run(clean, 'cmake.exe', [`-DBOUNDARY=${kind}`, '-DSELF_TEST=ON', '-P', boundary],
            `public ${kind} boundary gate failed`);
    }
    run(clean, process.execPath, [path.join(clean, 'tools/verify_source_manifest.js'), '--self-test'], 'snapshot source gate failed');
    run(clean, 'cmake.exe', ['-P', path.join(clean, 'tools/verify_resource_identity.cmake')], 'snapshot glyph gate failed');
    run(clean, process.execPath, [path.join(clean, 'tools/verify_governance.js'), '--self-test'], 'snapshot governance gate failed');
    const taskRoot = `t${task}-package`;
    const buildRun = path.join(clean, 'build', taskRoot, 'clean-build');
    run(clean, process.execPath, [path.join(clean, 'tools/build_core.js'), '--worker', '--task-root', taskRoot,
        '--run-name', 'clean-build', '--test-pattern', '^core/abi$', '--cache-root', path.join(repo, 'build/.ccache'),
        '--timeout-seconds', '600'], 'clean build worker failed', {
        timeout: 1230000, env: { ...process.env, WIN16STYLE_HEADLESS_RUN: headlessRun() },
    });
    const result = readJson(path.join(buildRun, 'result.json'));
    assert(result.status === 'passed' && result.exit_code === 0, 'clean build failed');
    const tree = path.join(clean, 'build/.ninja');
    run(clean, 'cmake.exe', ['--build', path.join(tree, 'x64'), '--target', 'check-classic-themes', '--parallel', '6'],
        'theme build and independent readback failed', { timeout: 120000 });
    copyCandidate(tree, candidate, readJson(path.join(clean, 'docs/etc/product-contract.json')));
    await auditDependencies(clean, tree, scratch, readJson(path.join(buildRun, 'toolchains.json')));
    const evidence = run(clean, process.execPath, [path.join(clean, 'tools/check_package.js'), candidate,
        '--source-root', clean, '--built-root', tree, '--task', task], 'candidate package gate failed', { capture: true });
    fs.writeFileSync(path.join(scratch, 'package.json'), evidence);
    writeJson(path.join(scratch, 'result.json'), { status: 'passed', exit_code: 0, candidate, clean_source: clean,
        physical_acceptance: 'pending', full_matrix: 'pending' });
}

async function main(args) {
    const { values } = parseArgs({ args, options: {
        'run-name': { type: 'string', default: 'candidate' },
        task: { type: 'string', default: '9' },
        worker: { type: 'boolean' },
    } });
    const scratch = packageScratch(repo, values.task, values['run-name']);
    const task = String(Number(values.task));
    const result = path.join(scratch, 'result.json');
    if (!values.worker) {
        const pid = await launchWorker(__filename, args, scratch);
        console.log(JSON.stringify({ pid, result, candidate: path.join(scratch, 'candidate'),
            timeout_seconds_per_build_architecture: 600, maximum_build_seconds: 1200 }));
        return;
    }
    fs.mkdirSync(scratch, { recursive: true });
    try {
        await build(scratch, task);
    } catch (error) {
        writeJson(result, { status: 'failed-or-inconclusive', error: error.message });
        throw error;
    }
}

main(process.argv.slice(2)).catch((error) => {
    console.error(error.message);
    process.exitCode = 1;
});

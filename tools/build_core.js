const assert = require('node:assert/strict');
const { execFileSync, spawn, spawnSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { assertRegularPath, descendants } = require('./windows_paths');

const repo = path.resolve(__dirname, '..');
const architectures = ['x86', 'x64'];
const triple = { x86: 'i686-w64-mingw32', x64: 'x86_64-w64-mingw32' };
const unix = (value) => value.replaceAll('\\', '/');
const read = (name) => fs.readFileSync(name, 'utf8').replace(/^\ufeff/, '');
const readJson = (name) => JSON.parse(read(name));
const writeJson = (name, value) => fs.writeFileSync(name, JSON.stringify(value, null, 2) + '\n');
const isFile = (name) => fs.statSync(name, { throwIfNoEntry: false })?.isFile();

function bounded(value, minimum, maximum, name) {
    assert(/^\d+$/.test(value) && Number(value) >= minimum && Number(value) <= maximum, 'invalid --' + name);
    return Number(value);
}

function configuration(args) {
    const { values: options } = parseArgs({ args, options: {
        'run-name': { type: 'string', default: 'core' },
        'task-root': { type: 'string', default: 't9-package' },
        'test-pattern': { type: 'string', default: '^core/abi$' },
        'build-root': { type: 'string', default: 'build/.ninja' },
        gcc32: { type: 'string', default: process.env.WIN16STYLE_GCC32 ?? '' },
        gcc64: { type: 'string', default: process.env.WIN16STYLE_GCC64 ?? '' },
        profile: { type: 'string', default: 'Focused' },
        targets: { type: 'string', default: 'all' },
        'build-jobs': { type: 'string', default: '8' },
        'test-jobs': { type: 'string', default: '4' },
        'cache-root': { type: 'string', default: path.join(repo, 'build/.ccache') },
        'timeout-seconds': { type: 'string', default: '180' },
        worker: { type: 'boolean' },
    } });
    const { profile, worker } = options;
    const targets = options.targets;
    assert(/^[a-z0-9-]+$/.test(options['run-name']), 'invalid --run-name');
    assert(/^(t[0-9]+|td-s[0-9]+)-[a-z-]+$/.test(options['task-root']), 'invalid --task-root');
    assert(/^[a-zA-Z0-9_/^$.*|()-]+$/.test(options['test-pattern']), 'invalid --test-pattern');
    assert(/^[a-zA-Z0-9_-]+(,[a-zA-Z0-9_-]+)*$/.test(targets), 'invalid --targets');
    assert(['Focused', 'Quick', 'Full'].includes(profile), 'invalid --profile');
    const scratch = path.join(repo, 'build', options['task-root'], options['run-name']);
    const build = path.resolve(repo, options['build-root']);
    assert(build.toLowerCase().startsWith(descendants(path.join(repo, 'build'))), 'build root must remain under this repository build/');
    const quick = profile === 'Quick';
    return {
        scratch, build, profile, worker, cache: path.resolve(options['cache-root']),
        targets: quick ? 'quick-tests' : profile === 'Full' ? 'all' : targets,
        selection: quick ? '.*' : profile === 'Full' ? '^(core|launch|propagate|demo|compatibility|checks)/.*$' : options['test-pattern'],
        gcc: { x86: options.gcc32, x64: options.gcc64 },
        buildJobs: bounded(options['build-jobs'], 1, 64, 'build-jobs'),
        testJobs: bounded(options['test-jobs'], 1, 32, 'test-jobs'),
        timeout: bounded(options['timeout-seconds'], 20, 600, 'timeout-seconds'),
    };
}

function onPath(name) {
    return (process.env.PATH ?? '').split(path.delimiter).filter(Boolean)
        .map((directory) => path.resolve(directory.replace(/^"|"$/g, ''), name)).filter(isFile);
}

function requiredTool(name) {
    const first = onPath(name)[0];
    assert(first, 'missing build tool: ' + name);
    return unix(fs.realpathSync(first));
}

function runText(executable, args) {
    return execFileSync(executable, args, { encoding: 'utf8', timeout: 10000, windowsHide: true }).trim();
}

function resolveCompiler(explicit, machine, ccache) {
    const candidates = explicit ? [path.resolve(explicit)] : [...onPath('gcc.exe'), path.join(path.dirname(ccache), 'gcc.exe'),
        ...['mingw32', 'mingw64', 'ucrt64'].map((prefix) => `C:/msys64/${prefix}/bin/gcc.exe`)];
    for (const candidate of new Set(candidates)) {
        if (!isFile(candidate)) continue;
        const probe = spawnSync(candidate, ['-dumpmachine'], { encoding: 'utf8', timeout: 10000, windowsHide: true });
        if (probe.status === 0 && probe.stdout.trim() === machine) return unix(fs.realpathSync(candidate));
    }
    throw new Error(`Native GCC ${machine} unavailable; set WIN16STYLE_GCC32/64 or --gcc32/--gcc64`);
}

function cmakeValue(value) {
    assert(!/\r|\n|\]==\]/.test(value), 'unsupported CMake value');
    return '[==[' + value + ']==]';
}

function previousCompiler(tree) {
    const cache = path.join(tree, 'CMakeCache.txt');
    if (!isFile(cache)) return null;
    const configured = /^CMAKE_C_COMPILER:[^=]+=(.+)$/m.exec(read(cache))?.[1].trim();
    if (configured) return configured;
    const root = path.join(tree, 'CMakeFiles');
    if (!fs.existsSync(root)) return null;
    for (const directory of fs.readdirSync(root).sort()) {
        const saved = path.join(root, directory, 'CMakeCCompiler.cmake');
        if (!isFile(saved)) continue;
        const match = /^set\(CMAKE_C_COMPILER "([^"]+)"\)/m.exec(read(saved));
        if (match) return match[1];
    }
    return null;
}

function quoteBatch(value) {
    assert(!/["%\r\n]/.test(value), 'unsupported batch metacharacter in path or argument');
    return '"' + value + '"';
}

function prepareBatch(config, tools, compiler, arch, tree, evidence) {
    const windres = unix(path.join(path.dirname(compiler), 'windres.exe'));
    assert(isFile(windres), 'matching windres missing: ' + arch);
    const toolchain = path.join(tree, 'toolchain.cmake');
    const flags = `--preprocessor="${compiler}" --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED`;
    const contents = [
        `set(CMAKE_C_COMPILER ${cmakeValue(compiler)} CACHE FILEPATH "Native C compiler" FORCE)`,
        `set(CMAKE_RC_COMPILER ${cmakeValue(windres)})`,
        `set(CMAKE_C_COMPILER_LAUNCHER ${cmakeValue(tools.ccache)})`,
        `set(CMAKE_RC_FLAGS ${cmakeValue(flags)})`, '',
    ].join('\n');
    if (!isFile(toolchain) || read(toolchain) !== contents) fs.writeFileSync(toolchain, contents);
    const old = previousCompiler(tree);
    const fresh = old && unix(old).toLowerCase() !== compiler.toLowerCase() ? ' --fresh' : '';
    const q = quoteBatch;
    const measure = (name) => `${q(process.execPath)} ${q(path.join(__dirname, 'run_test.js'))} --measure ${q(path.join(evidence, name + '-time.json'))} --`;
    const cacheTo = (name) => `${q(tools.ccache)} --print-stats > ${q(path.join(evidence, name))}`;
    const failure = (code) => `if not "%errorlevel%"=="0" exit /b ${code}`;
    const lines = [
        '@echo off', 'setlocal DisableDelayedExpansion',
        `set ${q('CCACHE_DIR=' + config.cache)}`, cacheTo('cache-before.txt'),
        `${measure('configure')} ${q(tools.cmake)}${fresh} -S ${q(repo)} -B ${q(tree)} -G Ninja` +
        ` -DCMAKE_TOOLCHAIN_FILE=${q(unix(toolchain))} -DCMAKE_MAKE_PROGRAM=${q(tools.ninja)}` +
        ` -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DWIN16STYLE_ARCH=${arch}` +
        ` -DWIN16STYLE_CACHE_ROOT=${q(unix(config.cache))} -DWIN16STYLE_X86_BUILD=${q(unix(path.join(config.build, 'x86')))}`,
        failure(2),
        `${measure('build')} ${q(tools.cmake)} --build ${q(tree)} --parallel ${config.buildJobs} --target ${config.targets.replaceAll(',', ' ')}`,
        failure(3),
        `set ${q('WIN16STYLE_CAPTURE_DIR=' + evidence)}`,
        `${measure('test')} ${q(tools.ctest)} --test-dir ${q(tree)} -R ${q(config.selection)}` +
        ` -j ${config.testJobs}${config.profile === 'Quick' ? ' -L quick' : ''} --output-on-failure --no-tests=error` +
        ` --output-junit ${q(path.join(evidence, 'results.xml'))}`,
        failure(4),
        `${q(process.execPath)} ${q(path.join(__dirname, 'check_core_binary.js'))} --arch ${arch} --build-root ${q(config.build)}`,
        failure(5), cacheTo('cache-after.txt'), 'exit /b 0', '',
    ];
    const batch = path.join(evidence, 'build.cmd');
    fs.writeFileSync(batch, lines.join('\r\n'));
    return batch;
}

function withLogs(directory, name, start) {
    const out = fs.openSync(path.join(directory, name + '.log'), 'w');
    try {
        const err = fs.openSync(path.join(directory, name + '.err'), 'w');
        try {
            return start(['ignore', out, err]);
        } finally {
            fs.closeSync(err);
        }
    } finally {
        fs.closeSync(out);
    }
}

function runArchitecture(supervisor, batch, evidence, arch, timeout) {
    const child = withLogs(evidence, 'run', (stdio) => spawn(supervisor,
        [String(timeout), batch], { stdio, windowsHide: true, cwd: repo }));
    writeJson(path.join(evidence, 'process.json'), { architecture: arch, pid: child.pid, timeout_seconds: timeout });
    return new Promise((resolve, reject) => {
        child.once('error', reject);
        child.once('close', (code) => {
            if (code === 124) reject(new Error(`Owned ${arch} build/test budget exceeded; inconclusive`));
            else if (code !== 0) reject(new Error(`${arch} build/test exit ${code}; inspect architecture run.log/run.err`));
            else resolve();
        });
    });
}

function junitName(value) {
    const entities = { amp: '&', quot: '"', apos: "'", lt: '<', gt: '>' };
    return value.replace(/&(amp|quot|apos|lt|gt|#\d+|#x[0-9a-fA-F]+);/g,
        (_, key) => entities[key] ?? String.fromCodePoint(key.startsWith('#x')
            ? Number.parseInt(key.slice(2), 16) : Number(key.slice(1))));
}

function testSummary(evidence, arch) {
    const xml = read(path.join(evidence, 'results.xml'));
    const cases = [...xml.matchAll(/<testcase\b([^>]*?)(?:\/>|>([\s\S]*?)<\/testcase>)/g)];
    assert(cases.length && !cases.some((match) => /<(failure|error)\b/.test(match[2] ?? '')), 'invalid or failed CTest report');
    const skipped = [];
    for (const [, attrs, body] of cases) {
        const name = /\bname="([^"]*)"/.exec(attrs)?.[1];
        assert(name, 'missing CTest report case name');
        if (/<skipped\b/.test(body ?? '')) skipped.push(junitName(name));
    }
    const elapsed = (stage) => readJson(path.join(evidence, stage + '-time.json')).seconds;
    return {
        architecture: arch, tests: cases.length, passed: cases.length - skipped.length, skipped,
        configure_seconds: elapsed('configure'), build_seconds: elapsed('build'), test_seconds: elapsed('test'),
    };
}

async function buildCore(config) {
    const { scratch, build, cache } = config;
    const tools = { cmake: requiredTool('cmake.exe'), ninja: requiredTool('ninja.exe'), ccache: requiredTool('ccache.exe') };
    tools.ctest = unix(path.join(path.dirname(tools.cmake), 'ctest.exe'));
    const compilers = Object.fromEntries(architectures.map((arch) => [arch, resolveCompiler(config.gcc[arch], triple[arch], tools.ccache)]));
    const supervisor = path.join(scratch, 'build-timeout.exe');
    assertRegularPath(supervisor, false);
    execFileSync(tools.ccache, [compilers.x64, '-std=c17', '-Wall', '-Wextra', '-Werror', '-municode',
        path.join(repo, 'tests/lib-win32/process_job.c'), '-o', supervisor], {
        env: { ...process.env, CCACHE_DIR: cache }, cwd: repo, timeout: 30000, windowsHide: true,
    });
    const toolchains = [];
    const tests = [];
    for (const name of ['run.log', 'run.err']) fs.writeFileSync(path.join(scratch, name), '');
    for (const arch of architectures) {
        const tree = path.join(build, arch);
        const evidence = path.join(scratch, arch);
        assertRegularPath(tree);
        assertRegularPath(evidence);
        fs.mkdirSync(evidence, { recursive: true });
        fs.mkdirSync(tree, { recursive: true });
        const compiler = compilers[arch];
        const batch = prepareBatch(config, tools, compiler, arch, tree, evidence);
        try {
            await runArchitecture(supervisor, batch, evidence, arch, config.timeout);
        } finally {
            for (const name of ['run.log', 'run.err']) {
                fs.appendFileSync(path.join(scratch, name), fs.readFileSync(path.join(evidence, name)));
            }
        }
        toolchains.push({ architecture: arch, compiler, target: runText(compiler, ['-dumpmachine']),
            version: runText(compiler, ['-dumpfullversion']),
            compiler_sha256: createHash('sha256').update(fs.readFileSync(compiler)).digest('hex') });
        tests.push(testSummary(evidence, arch));
    }
    writeJson(path.join(scratch, 'toolchains.json'), {
        toolchains, ninja: tools.ninja, ccache: tools.ccache, ccache_version: runText(tools.ccache, ['--version']).split(/\r?\n/)[0],
    });
    const skipped = tests.some((summary) => summary.skipped.length);
    writeJson(path.join(scratch, 'result.json'), {
        status: skipped ? 'passed-with-skips' : 'passed', exit_code: 0, architectures,
        selection: config.selection, profile: config.profile, targets: config.targets, build_jobs: config.buildJobs,
        test_jobs: config.testJobs, tests, build_root: build,
    });
    if (config.profile === 'Quick' && !skipped) console.log('QUICK PASS: focused targets and both architecture quick sets');
}

async function main(args) {
    const config = configuration(args);
    assertRegularPath(config.scratch);
    if (!config.worker) {
        fs.mkdirSync(path.dirname(config.scratch), { recursive: true });
        fs.mkdirSync(config.scratch);
        const child = withLogs(config.scratch, 'worker', (stdio) => spawn(process.execPath,
            [__filename, ...args, '--worker', '--cache-root', config.cache], { stdio, windowsHide: true, detached: true }));
        await new Promise((resolve, reject) => { child.once('spawn', resolve); child.once('error', reject); });
        child.unref();
        console.log(JSON.stringify({
            pid: child.pid, result: path.join(config.scratch, 'result.json'), log: path.join(config.scratch, 'run.log'),
            timeout_seconds_per_architecture: config.timeout, maximum_total_seconds: config.timeout * 2,
        }));
        return;
    }
    fs.mkdirSync(config.scratch, { recursive: true });
    try {
        assertRegularPath(config.cache);
        assertRegularPath(config.build);
        await buildCore(config);
    } catch (error) {
        writeJson(path.join(config.scratch, 'result.json'), { status: 'failed-or-inconclusive', error: error.message });
        throw error;
    }
}

if (require.main === module) {
    main(process.argv.slice(2)).catch((error) => {
        console.error(error.message);
        process.exitCode = 1;
    });
}

module.exports = { requiredTool, resolveCompiler };

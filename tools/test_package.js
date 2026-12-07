const assert = require('node:assert/strict');
const { execFileSync, spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const { setTimeout: delay } = require('node:timers/promises');
const { parseArgs } = require('node:util');
const { requiredTool } = require('./build_core');
const { headlessRun, ownedCommand } = require('./headless_run');
const { packageCases } = require('./package_cases');
const { caseSkipped, selectCases } = require('./package_plan');
const { setPackageProgress } = require('./package_progress');
const { hash, releaseNames } = require('./package_publication');
const { launchWorker, packageScratch, readJson, writeJson } = require('./package_worker');

const repo = path.resolve(__dirname, '..');
const maximumSeconds = 1800;
const elapsed = (start) => (performance.now() - start) / 1000;

function packageHashes(root, names) {
    const files = fs.readdirSync(root, { recursive: true, withFileTypes: true })
        .filter((entry) => !entry.isDirectory())
        .map((entry) => path.relative(root, path.join(entry.parentPath ?? entry.path, entry.name)).replaceAll('\\', '/'));
    assert.deepEqual(files.sort(), [...names].sort(), 'package file list changed');
    return Object.fromEntries(names.map((name) => [name, hash(path.join(root, name))]));
}

function caseCost(name, jobs) {
    if (/^(vcl-status-font-alias-|scroll-(frame|list|edit)-|ntw2ks-propagate-frame-|neutral-global-switch-)/.test(name)) return jobs;
    if (/^(font-layout|menu-cancel|dialogs|messages|tree-v[56]-)/.test(name)) return Math.min(2, jobs);
    return 1;
}

function startCase(supervisor, scratch, spec, cost) {
    assert(/^[a-z0-9-]+$/.test(spec.name), 'invalid case name');
    const directory = path.join(scratch, spec.name);
    fs.mkdirSync(directory);
    const stdout = path.join(directory, 'stdout.log');
    const stderr = path.join(directory, 'stderr.log');
    const out = fs.openSync(stdout, 'wx');
    let err;
    let child;
    try {
        err = fs.openSync(stderr, 'wx');
        child = spawn(supervisor, ownedCommand(spec.seconds, spec.command, spec.arguments), {
            cwd: directory, stdio: ['ignore', out, err], windowsHide: true,
            env: { ...process.env, WIN16STYLE_CAPTURE_DIR: directory },
        });
    } finally {
        fs.closeSync(out);
        if (err !== undefined) fs.closeSync(err);
    }
    const entry = { spec, cost, child, stdout, stderr, start: performance.now(), status: null };
    entry.closed = new Promise((resolve) => {
        child.once('error', (error) => { entry.error = error; });
        child.once('close', (code, signal) => { entry.status = { code, signal }; resolve(); });
    });
    return entry;
}

async function runCases(cases, supervisor, scratch, jobs) {
    const records = [];
    const running = new Set();
    let progressConflicts = 0;
    let lastProgress = -Infinity;
    let next = 0;
    const timer = performance.now();
    try {
        while (next < cases.length || running.size) {
            assert(elapsed(timer) < maximumSeconds, 'owned package run timed out');
            let used = [...running].reduce((sum, item) => sum + item.cost, 0);
            while (next < cases.length) {
                const spec = cases[next];
                const cost = caseCost(spec.name, jobs);
                if (used + cost > jobs) break;
                running.add(startCase(supervisor, scratch, spec, cost));
                used += cost;
                ++next;
            }
            if (elapsed(lastProgress) >= 1) {
                const progress = [...running].map(({ spec, child, start }) =>
                    ({ name: spec.name, pid: child.pid, seconds: elapsed(start), budget: spec.seconds }));
                if (!setPackageProgress(path.join(scratch, 'progress.json'), progress)) ++progressConflicts;
                lastProgress = performance.now();
            }
            for (const entry of running) {
                if (!entry.status) continue;
                running.delete(entry);
                if (entry.error) throw entry.error;
                const { spec, status } = entry;
                const code = status.code === null ? null : status.code | 0;
                const output = fs.readFileSync(entry.stdout, 'utf8') + fs.readFileSync(entry.stderr, 'utf8');
                const skipped = caseSkipped(spec.name, code, output);
                records.push({ name: spec.name, exit_code: code, skipped, command: spec.command,
                    arguments: spec.arguments, seconds: elapsed(entry.start) });
                writeJson(path.join(scratch, 'cases.json'), records);
                assert(code !== 124, 'owned test timed out: ' + spec.name);
                if (!skipped) {
                    assert(code === 0, `package test failed: ${spec.name}, exit ${code ?? status.signal}`);
                    for (const marker of spec.markers) assert(output.includes(marker), `missing marker ${marker} in ${spec.name}`);
                }
            }
            if (running.size) await delay(50);
        }
    } finally {
        for (const { child, status } of running) if (!status) child.kill();
        await Promise.all([...running].map(({ closed }) => closed));
    }
    return { records, progressConflicts, seconds: elapsed(timer) };
}

async function main(args) {
    const { values } = parseArgs({ args, options: {
        package: { type: 'string' }, 'build-root': { type: 'string' }, 'source-root': { type: 'string', default: repo },
        'run-name': { type: 'string', default: 'package-test' }, task: { type: 'string', default: '9' },
        'full-integration': { type: 'boolean', default: false }, focus: { type: 'string' },
        jobs: { type: 'string', default: '4' }, worker: { type: 'boolean' }, 'plan-only': { type: 'boolean' },
    } });
    assert(values.package && values['build-root'], 'expected --package and --build-root');
    assert(/^([1-9]|1[0-6])$/.test(values.jobs), 'invalid --jobs');
    const jobs = Number(values.jobs);
    const full = values['full-integration'];
    assert(values.focus === undefined || !full, 'focused and full integration modes cannot be combined');
    const scratch = packageScratch(repo, values.task, values['run-name']);
    const locations = {
        scratch, package: fs.realpathSync(values.package), build: fs.realpathSync(values['build-root']),
        source: fs.realpathSync(values['source-root']), node: process.execPath, cmake: requiredTool('cmake.exe'),
    };
    const plan = selectCases(packageCases(locations, full), values.focus);
    if (full) plan.coverage = 'full-integration';
    if (values['plan-only']) {
        console.log(JSON.stringify(plan));
        return;
    }
    const result = path.join(scratch, 'result.json');
    const progress = path.join(scratch, 'progress.json');
    if (!values.worker) {
        const pid = await launchWorker(__filename, args, scratch);
        console.log(JSON.stringify({ pid, result, progress, maximum_seconds: maximumSeconds }));
        return;
    }
    try {
        const contract = readJson(path.join(locations.source, 'docs/etc/product-contract.json'));
        const names = releaseNames(contract);
        const before = packageHashes(locations.package, names);
        const gate = execFileSync(process.execPath, [path.join(locations.source, 'tools/check_package.js'),
            locations.package, '--source-root', locations.source, '--built-root', locations.build, '--task', String(Number(values.task))],
        { encoding: 'utf8', timeout: 30000, windowsHide: true });
        fs.writeFileSync(path.join(scratch, 'package-before.json'), gate);
        const fixtures = path.join(scratch, 'package-fixtures.json');
        writeJson(fixtures, { package: locations.package, build: locations.build, scratch,
            names, themes: contract.themes, cases: plan.cases.map(({ name }) => name) });
        execFileSync(locations.cmake, [`-DPLAN=${fixtures}`, '-P', path.join(__dirname, 'package_fixtures.cmake')],
            { windowsHide: true, timeout: 60000 });
        const { records, progressConflicts, seconds } = await runCases(
            plan.cases, headlessRun(), scratch, jobs);
        const after = packageHashes(locations.package, names);
        assert.deepEqual(after, before, 'package changed during testing');
        const skipped = records.filter((item) => item.skipped).map((item) => item.name);
        const status = 'passed' + (plan.coverage === 'focused' ? '-focused' : '') + (skipped.length ? '-with-skips' : '');
        writeJson(result, { status, coverage: plan.coverage, requested_cases: plan.requested,
            selected_cases: plan.cases.map((item) => item.name), omitted_cases: plan.omitted, seconds, jobs,
            cases: records.length, skipped, progress_sharing_conflicts: progressConflicts,
            full_integration: full, package: locations.package, sha256: after, physical_input: 'not-tested',
            core_matrix: 'separate Build-Core matrix required' });
    } catch (error) {
        writeJson(result, { status: 'failed-or-inconclusive', error: error.message });
        throw error;
    }
}

if (require.main === module) main(process.argv.slice(2)).catch((error) => {
    console.error(error.message);
    process.exitCode = 1;
});

module.exports = { runCases };

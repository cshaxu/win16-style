const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const { readJson, writeJson } = require('./package_worker');
const { assertRegularPath } = require('./windows_paths');
const { requiredTool } = require('./build_core');

const hash = (file) => createHash('sha256').update(fs.readFileSync(file)).digest('hex');
const currentHash = (file) => fs.lstatSync(file, { throwIfNoEntry: false }) ? hash(file) : null;
const baselineHash = (baseline, name) => baseline.artifacts[name]?.sha256 ?? baseline.theme_artifacts[name];

function releaseNames(contract) {
    const names = [...contract.themes, ...contract.components.flatMap((component) =>
        component.artifacts.map((artifact) => artifact.name))];
    for (const name of [...names, ...contract.retired]) {
        assert(!/[:\\]/.test(name) && name.split('/').every((part) => part && part !== '.' && part !== '..'),
            'invalid release path: ' + name);
    }
    return [...names.filter((name) => name !== 'run16s.exe'), 'run16s.exe'];
}

function planPublication(destinations, scratch, contract, baseline, tested) {
    const names = releaseNames(contract);
    const records = [];
    assertRegularPath(scratch);
    for (const destination of destinations) {
        assertRegularPath(destination);
        assert(fs.existsSync(destination) && path.parse(destination).root.toLowerCase() === path.parse(scratch).root.toLowerCase(),
            'invalid or cross-volume destination: ' + destination);
        for (const name of [...names, ...contract.retired]) {
            const target = path.join(destination, name);
            assertRegularPath(target, false);
            const before = currentHash(target);
            const retired = contract.retired.includes(name);
            const previous = baselineHash(baseline, name);
            assert(!retired || !before || before === previous, 'unrecognized file at retirement path: ' + target);
            const expected = retired ? null : tested.sha256[name];
            if (contract.themes.includes(name)) {
                assert(!before || before === expected || before === previous, 'unrecognized file at theme destination: ' + target);
            }
            if (before === expected) continue;
            const index = records.length;
            records.push({ name, path: target, before, expected, backup: path.join(scratch, 'before-' + index),
                staged: path.join(scratch, 'next-' + index), saved: false, placed: false });
        }
    }
    return records;
}

function publish(packagePath, destinations, scratch, contract, tested, records, evidence) {
    const cmake = requiredTool('cmake.exe');
    fs.mkdirSync(path.dirname(scratch), { recursive: true });
    fs.mkdirSync(scratch);
    const verify = destinations.flatMap((directory) => [
        ...releaseNames(contract).map((name) => ({ path: path.join(directory, name), expected: tested.sha256[name] })),
        ...contract.retired.map((name) => ({ path: path.join(directory, name), expected: null })),
    ]);
    const receipt = path.join(scratch, 'result.json');
    const plan = path.join(scratch, 'publication-plan.json');
    writeJson(plan, { scratch, package: packagePath, evidence, test_status: tested.status, files: records, verify });
    const run = (args) => spawnSync(cmake, [`-DPLAN=${plan}`, ...args, '-P', path.join(__dirname, 'package_transaction.cmake')],
        { windowsHide: true, encoding: 'utf8', timeout: 120000 });
    const result = run([]);
    let status;
    try {
        status = fs.existsSync(receipt) ? readJson(receipt).status : undefined;
    } catch (error) {
        if (!(error instanceof SyntaxError) || result.status === 0) throw error;
    }
    if (result.status === 0 && status === 'passed') return;
    if (!['failed', 'passed'].includes(status) && fs.existsSync(path.join(scratch, 'journal.json'))) {
        const recovered = run(['-DRECOVER=ON']);
        throw new Error((result.error?.message ?? result.stderr.trim()) + '\n' +
            (recovered.error?.message ?? recovered.stderr.trim()));
    }
    throw new Error(result.error?.message ?? (result.stderr.trim() || 'publication failed: ' + result.status));
}

module.exports = { hash, releaseNames, planPublication, publish };

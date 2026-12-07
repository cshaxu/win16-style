const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const { writeJson } = require('./package_worker');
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
    const moveScript = path.join(__dirname, 'move_without_replace.cmake');
    const moveNew = (from, to) => execFileSync(cmake, [
        `-DSOURCE=${from}`, `-DDESTINATION=${to}`, '-P', moveScript,
    ], { windowsHide: true, timeout: 15000 });
    fs.mkdirSync(path.dirname(scratch), { recursive: true });
    fs.mkdirSync(scratch);
    const receipt = path.join(scratch, 'result.json');
    for (const record of records) {
        if (!record.expected) continue;
        fs.copyFileSync(path.join(packagePath, record.name), record.staged, fs.constants.COPYFILE_EXCL);
        assert.equal(hash(record.staged), record.expected, 'staged digest mismatch: ' + record.path);
        fs.mkdirSync(path.dirname(record.path), { recursive: true });
    }
    writeJson(receipt, { status: 'prepared', files: records });
    try {
        for (const record of records) {
            assertRegularPath(record.path, false);
            assert.equal(currentHash(record.path), record.before, 'destination changed since preflight: ' + record.path);
            if (record.before) {
                moveNew(record.path, record.backup);
                record.saved = true;
            }
            if (record.expected) {
                moveNew(record.staged, record.path);
                record.placed = true;
            }
        }
        for (const directory of destinations) {
            for (const name of releaseNames(contract)) {
                assert.equal(hash(path.join(directory, name)), tested.sha256[name], 'published digest mismatch: ' + name);
            }
            for (const name of contract.retired) {
                assert(!fs.existsSync(path.join(directory, name)), 'retired file still present: ' + name);
            }
        }
        writeJson(receipt, { status: 'passed', test_status: tested.status, package: packagePath, evidence, files: records });
    } catch (error) {
        const rollback = [];
        for (const record of [...records].reverse()) {
            try {
                if (record.placed) {
                    assert.equal(hash(record.path), record.expected, 'replacement changed before rollback');
                    moveNew(record.path, record.staged);
                    record.placed = false;
                }
                if (record.saved) {
                    moveNew(record.backup, record.path);
                    assert.equal(hash(record.path), record.before, 'rollback digest mismatch');
                    record.saved = false;
                }
            } catch (failure) {
                rollback.push(record.path + ': ' + failure.message);
            }
        }
        writeJson(receipt, { status: 'failed', error: error.message, rollback_errors: rollback, files: records });
        throw new Error(`Publish failed: ${error.message}. Rollback errors: ${rollback.join(', ')}`);
    }
}

module.exports = { hash, releaseNames, planPublication, publish };

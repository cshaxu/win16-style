const assert = require('node:assert/strict');
const { spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const { assertRegularPath } = require('./windows_paths');

const readJson = (name) => JSON.parse(fs.readFileSync(name, 'utf8').replace(/^\ufeff/, ''));
const writeJson = (name, value) => fs.writeFileSync(name, JSON.stringify(value, null, 2) + '\n');

function packageScratch(repo, taskText, name) {
    assert(/^\d+$/.test(taskText) && Number(taskText) >= 1 && Number(taskText) <= 65535, 'invalid --task');
    assert(/^[a-z0-9-]+$/.test(name), 'invalid --run-name');
    const root = path.join(repo, 'build', `t${Number(taskText)}-package`, name);
    assertRegularPath(root);
    return root;
}

async function launchWorker(script, args, scratch) {
    fs.mkdirSync(path.dirname(scratch), { recursive: true });
    fs.mkdirSync(scratch);
    const out = fs.openSync(path.join(scratch, 'worker.log'), 'wx');
    let err;
    let child;
    try {
        err = fs.openSync(path.join(scratch, 'worker.err'), 'wx');
        child = spawn(process.execPath, [script, ...args, '--worker'], {
            stdio: ['ignore', out, err], windowsHide: true, detached: true,
        });
    } finally {
        fs.closeSync(out);
        if (err !== undefined) fs.closeSync(err);
    }
    await new Promise((resolve, reject) => { child.once('spawn', resolve); child.once('error', reject); });
    child.unref();
    return child.pid;
}

module.exports = { launchWorker, packageScratch, readJson, writeJson };

const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

function systemExecutable(name) {
    assert(process.env.SystemRoot, 'SystemRoot is required');
    return path.join(process.env.SystemRoot, 'System32', name);
}

// libuv does not expose every Windows reparse attribute through lstat.
function reparseEntries(directory) {
    if (process.platform !== 'win32') return new Set();
    const result = spawnSync(systemExecutable('cmd.exe'), ['/d', '/u', '/c', 'dir /b /a:l'],
        { cwd: directory, windowsHide: true, timeout: 10000 });
    if (result.error) throw result.error;
    assert(result.status === 0 || (result.status === 1 && !result.stdout.length), 'cannot query Windows reparse points');
    return new Set(result.stdout.toString('utf16le').toLowerCase().split(/\r?\n/).filter(Boolean));
}

function assertRegularPath(target, directory = true) {
    let current = path.resolve(target);
    let expectDirectory = directory;
    while (true) {
        const stat = fs.lstatSync(current, { throwIfNoEntry: false });
        const parent = path.dirname(current);
        if (stat) {
            assert(!stat.isSymbolicLink() && (expectDirectory ? stat.isDirectory() : stat.isFile()),
                'unexpected path type: ' + current);
            assert(parent === current || !reparseEntries(parent).has(path.basename(current).toLowerCase()),
                'reparse point in path: ' + current);
        }
        if (parent === current) return;
        current = parent;
        expectDirectory = true;
    }
}

function descendants(name) {
    // resolve() normalizes a directory's final separator, and realpath is
    // handled separately by assertRegularPath so links do not bypass checks.
    const key = path.resolve(name).toLowerCase();
    return key.endsWith(path.sep) ? key : key + path.sep;
}

module.exports = { assertRegularPath, descendants, reparseEntries, systemExecutable };

const { spawnSync } = require('node:child_process');

function setPackageProgress(supervisor, name, value) {
    const child = spawnSync(supervisor, ['--write-progress', name, JSON.stringify(value, null, 2) + '\n'],
        { windowsHide: true, encoding: 'utf8', timeout: 10000 });
    if (child.error) throw child.error;
    if (child.status === 77) return false;
    if (child.status !== 0) throw new Error('progress update failed: ' + (child.stderr.trim() || child.status));
    return true;
}

module.exports = { setPackageProgress };

const assert = require('node:assert/strict');
const { spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const { setTimeout: delay } = require('node:timers/promises');
const { setPackageProgress } = require('../../tools/package_progress');

async function verify() {
    const cmake = process.argv[2];
    assert(cmake && process.env.WIN16STYLE_CAPTURE_DIR, 'expected CMake and owned capture directory');
    const target = path.join(fs.realpathSync(process.env.WIN16STYLE_CAPTURE_DIR), 'progress-lock.json');
    const ready = target + '.ready';
    const release = target + '.release';
    fs.writeFileSync(target, 'old', { flag: 'wx' });
    const reader = spawn(cmake, [`-DTARGET=${target}`, `-DREADY=${ready}`, `-DRELEASE=${release}`,
        '-P', path.join(__dirname, 'hold_progress_lock.cmake')], { windowsHide: true, stdio: 'inherit' });
    let status;
    const exited = new Promise((resolve) => {
        reader.once('error', () => { status = null; resolve(status); });
        reader.once('close', (code) => { status = code; resolve(status); });
    });
    try {
        const deadline = Date.now() + 5000;
        while (!fs.existsSync(ready) && status === undefined && Date.now() < deadline) await delay(25);
        assert(fs.existsSync(ready), 'CMake did not acquire Windows sharing lock');
        assert.throws(() => fs.writeFileSync(target, 'new', { flag: 'r+' }), { code: 'EBUSY' });
        assert.equal(setPackageProgress(target, { value: 1 }), false);
    } finally {
        fs.writeFileSync(release, '');
        await exited;
    }
    assert.equal(await exited, 0, 'reader did not release the sharing lock');
    assert.equal(fs.readFileSync(target, 'utf8'), 'old', 'locked write truncated the previous snapshot');
    assert(setPackageProgress(target, { value: 2 }));
    assert.equal(JSON.parse(fs.readFileSync(target, 'utf8')).value, 2);
    assert.throws(() => setPackageProgress(path.join(path.dirname(target), 'absent/progress.json'), {}), { code: 'ENOENT' });
    console.log('PACKAGE_PROGRESS_LOCK PASS old-fails locked-skip recovered nonsharing-fails');
}

verify().catch((error) => {
    console.error(error.message);
    process.exitCode = 1;
});

const assert = require('node:assert/strict');
const { spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const { setPackageProgress } = require('../../tools/package_progress');

async function verify() {
    const supervisor = process.argv[2];
    assert(supervisor && process.env.WIN16STYLE_CAPTURE_DIR, 'expected supervisor and owned capture directory');
    const target = path.join(fs.realpathSync(process.env.WIN16STYLE_CAPTURE_DIR), 'progress-lock.json');
    fs.writeFileSync(target, 'old', { flag: 'wx' });
    const reader = spawn(supervisor, ['--hold-progress', target], { windowsHide: true, stdio: ['pipe', 'pipe', 'inherit'] });
    const timer = setTimeout(() => reader.kill(), 10000);
    const exited = new Promise((resolve) => { reader.once('error', () => resolve(null)); reader.once('close', resolve); });
    let ready = '';
    try {
        for await (const chunk of reader.stdout) {
            ready += chunk.toString();
            if (ready.includes('PROGRESS LOCK READY')) break;
        }
        assert(ready.includes('PROGRESS LOCK READY'), 'reader did not acquire Windows sharing lock');
        assert.throws(() => fs.writeFileSync(target, 'new'));
        assert.equal(setPackageProgress(supervisor, target, { value: 1 }), false);
    } finally {
        if (reader.exitCode === null && !reader.signalCode && reader.pid) reader.stdin.end('x');
        await exited;
        clearTimeout(timer);
    }
    assert.equal(await exited, 0, 'reader did not release the sharing lock');
    assert(setPackageProgress(supervisor, target, { value: 2 }));
    assert.equal(JSON.parse(fs.readFileSync(target, 'utf8')).value, 2);
    assert.throws(() => setPackageProgress(supervisor, path.join(path.dirname(target), 'absent/progress.json'), {}));
    console.log('PACKAGE_PROGRESS_LOCK PASS old-fails locked-skip recovered nonsharing-fails');
}

verify().catch((error) => {
    console.error(error.message);
    process.exitCode = 1;
});

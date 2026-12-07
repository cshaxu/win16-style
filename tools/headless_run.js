const assert = require('node:assert/strict');
const { createHash } = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const { assertRegularPath } = require('./windows_paths');

function headlessRun() {
    const executable = path.resolve(process.env.WIN16STYLE_HEADLESS_RUN ??
        path.join(__dirname, '../build/.tools/headless-run/v2.0.0/headless-run.exe'));
    assertRegularPath(executable, false);
    assert(fs.existsSync(executable), 'install headless-run with cmake -P tools/headless_run.cmake or set WIN16STYLE_HEADLESS_RUN');
    const actual = createHash('sha256').update(fs.readFileSync(executable)).digest('hex');
    assert.equal(actual, 'e3758a557a20fcfce2d7555f624ba76c4e233eaac059212235c875ce23d5d0d8',
        'headless-run v2.0.0 SHA-256 mismatch');
    return executable;
}

function ownedCommand(seconds, command, args = []) {
    return ['--tray=false', '--timeout', seconds + 's', '--', command, ...args];
}

module.exports = { headlessRun, ownedCommand };

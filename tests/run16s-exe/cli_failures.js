const { spawnSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const { strict: assert } = require('node:assert');

function invoke(exe, args, options) {
    const child = spawnSync(exe, args, { encoding: 'utf8', timeout: 20000, windowsHide: true, ...options });
    if (child.error) throw child.error;
    return child;
}

function main([launcher, dll32, dll64, target32, target64]) {
    assert(launcher && dll32 && dll64 && target32 && target64, 'expected launcher, both DLLs and both fixtures');
    assert(process.env.SystemRoot && process.env.WIN16STYLE_CAPTURE_DIR, 'expected SystemRoot and an owned capture directory');
    const windows = path.resolve(process.env.SystemRoot);
    function processPresent(image) {
        const child = invoke(target64, ['--process-present', image]);
        assert(child.status === 0 || child.status === 1, 'process snapshot failed: ' + child.stderr);
        return child.status === 0;
    }
    assert(processPresent(path.basename(process.execPath)), 'process snapshot self-check failed');

    const root = path.join(fs.realpathSync(process.env.WIN16STYLE_CAPTURE_DIR), 'cli-failures');
    fs.mkdirSync(root);
    function stage(folder) {
        fs.mkdirSync(folder);
        for (const source of [launcher, dll32, dll64]) {
            fs.copyFileSync(source, path.join(folder, path.basename(source)));
        }
        for (const family of ['Win16', 'Win2K']) {
            fs.cpSync(path.join(path.dirname(launcher), family), path.join(folder, family), { recursive: true });
        }
    }

    // The x64 launcher imports ntwshk64.dll. Only the x86 payload can be
    // invalidated while the launcher still reaches target-creation rollback.
    for (const family of ['Win16', 'Win2K']) {
        for (const kind of ['missing', 'wrong-width', 'corrupt']) {
            const folder = path.join(root, `${family}-32-${kind}`);
            stage(folder);
            const changed = path.join(folder, path.basename(dll32));
            if (kind === 'missing') fs.unlinkSync(changed);
            else if (kind === 'wrong-width') fs.copyFileSync(dll64, changed);
            else fs.writeFileSync(changed, 'MZ truncated native image');
            const image = `cli-${process.pid}-${family}-32-${kind}.exe`;
            const owned = path.join(folder, image);
            fs.copyFileSync(target32, owned);
            assert(!processPresent(image), 'target name already in use: ' + image);
            const child = invoke(path.join(folder, path.basename(launcher)), [family, owned,
                'styled', 'two words', 'quote"inside', 'trailing\\', '', '中文 αβ'],
                { env: { ...process.env, WIN16STYLE_CAPTURE_DIR: folder } });
            const error = kind === 'missing' ? 2 : 193;
            assert(child.status === 6 && child.stderr.includes('installation/resume') && child.stderr.includes(`(${error})`),
                `CLI ROLLBACK FAIL style=${family} ${kind} code=${child.status} stderr=${child.stderr}`);
            assert(!fs.readdirSync(folder).some((name) => /^target-.*\.txt$/.test(name)), 'target entered after failed installation');
            assert(!processPresent(image), 'target remains after rollback: ' + image);
            console.log(`${family} ROLLBACK PASS width=32 ${kind}, Windows error=${error}, no target entry, no target process`);
        }
    }

    const healthy = path.join(root, 'healthy');
    stage(healthy);
    const command = 'set /p WIN16STYLE_IO=& echo STDOUT:!WIN16STYLE_IO!& echo STDERR:ok 1>&2& exit /b 37';
    for (const [width, system] of [[32, 'SysWOW64'], [64, 'System32']]) {
        for (const family of ['Win16', 'Win2K']) {
            const child = invoke(path.join(healthy, 'run16s.exe'),
                [family, path.join(windows, system, 'cmd.exe'), '/d', '/v:on', '/c', command], { input: 'piped input\r\n' });
            assert(child.status === 37 && child.stdout.includes('STDOUT:piped input') && child.stderr.includes('STDERR:ok'),
                `CLI IO/EXIT FAIL width=${width} wait=${family}: ${child.status} ${child.stdout} ${child.stderr}`);
            console.log(`CLI IO/EXIT PASS width=${width} wait=${family}: stdin/stdout/stderr preserved, exit=${child.status}`);
        }
    }
}

try {
    main(process.argv.slice(2));
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}

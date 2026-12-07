const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { hash } = require('./package_publication');

function prepareFixtures(locations, names, contract, cases) {
    const { package: published, build, scratch } = locations;
    const selected = new Set(cases.map((item) => item.name));
    const compatibility = path.join(scratch, 'compatibility-fixture');
    const dlls = [path.join(build, 'x86/ntw16s32.dll'), path.join(build, 'x64/ntw16s64.dll')];
    const shared = ['ntwshk32.dll', 'ntwshk64.dll'].map((name) => path.join(published, name));
    const x64 = (name) => path.join(build, 'x64', name);
    function copy(source, target) {
        fs.mkdirSync(path.dirname(target), { recursive: true });
        fs.copyFileSync(source, target, fs.constants.COPYFILE_EXCL);
    }
    function copyTo(directory, files) {
        for (const file of files) copy(file, path.join(directory, path.basename(file)));
    }
    function equal(file, expected) {
        assert.equal(hash(file), hash(expected), 'fixture DLL differs: ' + file);
    }
    copyTo(compatibility, [...dlls, path.join(build, 'x86/ntw2ks32.dll'), x64('ntw2ks64.dll'), x64('demo.exe')]);
    for (const name of names) copy(path.join(published, name), path.join(compatibility, name));
    if (cases.some(({ name }) => name.startsWith('neutral-global-switch-'))) {
        const target = path.join(scratch, 'owned-neutral');
        copy(x64('global-hook-owner.exe'), path.join(target, 'run16s.exe'));
        copy(path.join(published, 'run16s.exe'), path.join(target, 'candidate.exe'));
        copyTo(target, shared);
        for (const name of contract.themes) copy(path.join(published, name), path.join(target, name));
    }
    function globalFixture(directory, launcher, checkCopies = false) {
        const target = path.join(scratch, directory);
        copy(launcher, path.join(target, 'run16s.exe'));
        copyTo(target, [...dlls, ...shared]);
        if (checkCopies) for (const dll of dlls) {
            const name = path.basename(dll);
            equal(path.join(target, name), path.join(compatibility, name));
        }
    }
    for (const [name, directory, launcher] of [
        ['global-parent-owned', 'parent-owned', 'global-parent-owned.exe'],
        ['global-start-failure', 'start-failure', 'global-start-failure.exe'],
        ['global-sweep-failure', 'sweep-failure', 'global-start-failure.exe'],
        ['global-sweep-timeout', 'sweep-timeout', 'global-start-failure.exe'],
    ]) {
        if (selected.has(name)) globalFixture(directory, x64(launcher), true);
    }
    if (selected.has('global-cross-directory')) {
        fs.cpSync(compatibility, path.join(scratch, 'cross-directory'), { recursive: true, force: false, errorOnExist: true });
    }
    for (const [index, arch] of ['x86', 'x64'].entries()) {
        const bits = index === 0 ? 32 : 64;
        if (selected.has('global-style-cycle-' + arch)) {
            const target = path.join(scratch, 'style-cycle-' + arch);
            copyTo(target, [path.join(build, arch, 'core-global-style-bridge.exe')]);
            for (const name of [`ntw16s${bits}.dll`, `ntw2ks${bits}.dll`, `ntwshk${bits}.dll`]) {
                const expected = path.join(compatibility, name);
                copyTo(target, [expected]);
                equal(path.join(target, name), expected);
            }
        }
        if (selected.has('global-start-' + arch) || selected.has('global-start-remote-' + arch)) {
            globalFixture('start-' + arch, path.join(build, arch, 'global-start-fixture/run16s.exe'));
        }
        if (selected.has('global-hook-local-' + arch)) {
            globalFixture('local-hook-' + arch, x64('global-hook-owner.exe'), true);
        }
        for (const stem of ['global-attach', 'global-manager']) {
            if (selected.has(stem + '-' + arch)) {
                equal(path.join(build, arch, stem + '-fixture', `ntw16s${bits}.dll`), dlls[index]);
            }
        }
        if (selected.has('global-unsupported-later-' + arch) || selected.has('global-unsupported-existing-' + arch)) {
            equal(path.join(build, arch, 'global-manager-unsupported-fixture', `ntw16s${bits}.dll`), dlls[index]);
        }
    }
}

module.exports = { prepareFixtures };

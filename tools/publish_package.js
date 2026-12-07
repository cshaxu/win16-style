const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const { parseArgs } = require('node:util');
const { packageScratch, readJson } = require('./package_worker');
const { assertCoverage } = require('./package_plan');
const { hash, releaseNames, planPublication, publish } = require('./package_publication');
const { assertRegularPath } = require('./windows_paths');

const repo = path.resolve(__dirname, '..');

function main() {
    const { values } = parseArgs({ options: {
        package: { type: 'string' }, 'test-result': { type: 'string' }, 'build-result': { type: 'string' },
        'run-name': { type: 'string', default: 'publish' }, task: { type: 'string', default: '9' },
        'validate-only': { type: 'boolean' },
    } });
    const scratch = packageScratch(repo, values.task, values['run-name']);
    assert(values.package, 'expected --package');
    const buildResult = values['build-result'];
    const testResult = values['test-result'];
    assert(Boolean(testResult) !== Boolean(buildResult), 'provide exactly one of --build-result or --test-result');
    const contract = readJson(path.join(repo, 'docs/etc/product-contract.json'));
    const names = releaseNames(contract);
    assertRegularPath(values.package);
    const packagePath = fs.realpathSync(values.package);
    const evidence = fs.realpathSync(buildResult ?? testResult);
    const gate = [packagePath, '--task', String(Number(values.task))];
    let tested;
    if (buildResult) {
        const build = readJson(evidence);
        assert(build.status === 'passed' && build.exit_code === 0 && fs.realpathSync(build.candidate) === packagePath,
            'a passed matching clean build is required');
        gate.push('--source-root', build.clean_source, '--built-root', path.join(build.clean_source, 'build/.ninja'));
        tested = { status: 'pending-post-publication', skipped: [],
            sha256: Object.fromEntries(names.map((name) => [name, hash(path.join(packagePath, name))])) };
    } else {
        tested = readJson(evidence);
        assert(['passed', 'passed-with-skips', 'passed-focused', 'passed-focused-with-skips'].includes(tested.status),
            'only a passed actual-package result may be published');
        assertCoverage(tested);
    }
    const manifest = JSON.parse(execFileSync(process.execPath, [path.join(__dirname, 'check_package.js'), ...gate],
        { encoding: 'utf8', timeout: 30000, windowsHide: true }));
    for (const name of names) {
        const digest = manifest.artifacts[name]?.sha256 ?? manifest.theme_artifacts[name];
        assert(digest && digest === tested.sha256[name], 'tested hash mismatch: ' + name);
    }
    const baseline = readJson(path.join(repo, 'docs/etc/release.json'));
    const destinations = [path.join(repo, 'assets'), 'O:\\winnt'];
    const records = planPublication(destinations, scratch, contract, baseline, tested);
    if (values['validate-only']) {
        console.log('PUBLISH VALIDATION PASS: seven files and retirement ownership verified');
        return;
    }
    publish(packagePath, destinations, scratch, contract, tested, records, evidence);
    console.log('PUBLISH PASS: seven files verified and legacy files retired from both release paths');
}

try {
    main();
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}

const assert = require('node:assert/strict');
const { mandatory, selectCases, assertCoverage, caseSkipped } = require('../../tools/package_plan');

const cases = [...mandatory, 'target-a', 'target-b'].map((name) => ({ name }));
const all = selectCases(cases);
assert.equal(all.coverage, 'standard');
assert.equal(all.cases.length, 10);
assert.deepEqual(all.omitted, []);
const focus = selectCases(cases, 'target-a');
assert.equal(focus.coverage, 'focused');
assert.equal(focus.cases.length, 9);
assert.deepEqual(focus.omitted, ['target-b']);
for (const bad of ['', 'target-a,target-a', 'missing', 'target-a,', 'abi-x86', 'TARGET-A']) {
    assert.throws(() => selectCases(cases, bad), undefined, `invalid plan accepted: ${bad}`);
}
assert.throws(() => selectCases(cases.filter(({ name }) => name !== 'abi-x64'), 'target-a'), /missing mandatory case/);
const result = { status: 'passed-focused', coverage: 'focused', full_integration: false,
    selected_cases: focus.cases.map(({ name }) => name), requested_cases: ['target-a'],
    omitted_cases: ['target-b'], cases: 9, skipped: [] };
assertCoverage(result);
for (const mutation of [
    { selected_cases: result.selected_cases.filter((name) => name !== 'abi-x64'), cases: 8 },
    { cases: 8 }, { omitted_cases: ['target-a'] }, { coverage: 'standard' },
    { full_integration: true }, { skipped: ['target-a'] },
]) {
    assert.throws(() => assertCoverage({ ...result, ...mutation }), undefined, JSON.stringify(mutation));
}
for (const [name, code, output, expected] of [
    ['ntw2ks-frame-aware-fixed-x86', 77, 'WIN2K DPI AWARE SKIP error=5\n', true],
    ['ntw2ks-frame-aware-resize-x64', 1, 'WIN2K DPI AWARE SKIP error=5\n', false],
    ['other', 77, 'WIN2K DPI AWARE SKIP error=5\n', false],
    ['vb5-checklist-dpi144-32', 77, 'VB_CHECKLIST_144_SKIP dpi=96\n', true],
    ['vb6-checklist-dpi144-64', 77, 'VB_CHECKLIST_144_SKIP dpi=144\n', false],
    ['vb6-checklist-dpi144-64', 1, 'VB_CHECKLIST_144_SKIP dpi=96\n', false],
    ['other', 77, 'VB_CHECKLIST_144_SKIP dpi=96\n', false],
    ['vb5-checklist-dpi144-32', 77, 'VB_CHECKLIST_144_SKIP dpi=0\n', false],
    ['vb5-checklist-dpi144-32', 77, 'VB_CHECKLIST_144_SKIP dpi=96 extra\n', false],
    ['vcl-status-font-alias-32', 2, 'ALIAS_SKIP no_handle_reuse attempts=1200\n', true],
    ['vcl-status-font-alias-64', 1, 'ALIAS_SKIP no_handle_reuse attempts=1200\n', false],
    ['other', 2, 'ALIAS_SKIP no_handle_reuse attempts=1200\n', false],
    ['vcl-status-font-alias-32', 2, 'ALIAS_SKIP no_handle_reuse attempts=1200 extra\n', false],
    ['ntw2ks-print-frame-x86', 77, 'WIN2K PRINT SKIP no_default_printer\n', true],
    ['ntw2ks-print-frame-x64', 1, 'WIN2K PRINT SKIP no_default_printer\n', false],
    ['ntw2ks-printex-frame-x86', 77, 'WIN2K PRINTEX SKIP no_default_printer\n', true],
    ['ntw2ks-printex-frame-x64', 1, 'WIN2K PRINTEX SKIP no_default_printer\n', false],
    ['other', 77, 'WIN2K PRINTEX SKIP no_default_printer\n', false],
    ['other', 77, 'WIN2K PRINT SKIP no_default_printer\n', false],
    ['other', 2, 'PRIVATE_DESKTOP_CREATE_FAIL error=5', true],
    ['other', 2, 'PRIVATE_DESKTOP_CREATE_FAIL error=6', false],
]) assert.equal(caseSkipped(name, code, output), expected, `${name} ${code} ${output}`);

console.log('PACKAGE_PLAN PASS default focused unknown duplicate empty missing-required rejected');

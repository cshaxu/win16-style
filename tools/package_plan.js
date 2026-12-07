const assert = require('node:assert/strict');

const mandatory = ['progress-sharing', 'plan-selection', 'abi-x86', 'abi-x64',
    'demo-boundary', 'demo-pair', 'automatic', 'propagation'];
const unique = (names) => new Set(names.map((name) => name.toLowerCase())).size === names.length;

function selectCases(cases, focus) {
    const names = cases.map((item) => item.name);
    assert(unique(names), 'duplicate registered package case');
    if (focus === undefined) return { coverage: 'standard', cases, requested: [], omitted: [] };
    assert(/^[a-z0-9-]+(,[a-z0-9-]+)*$/.test(focus), 'invalid focused case list');
    const requested = focus.split(',');
    assert(unique(requested), 'duplicate focused case');
    for (const name of requested) assert(names.includes(name), 'unknown focused case: ' + name);
    for (const name of mandatory) assert(names.includes(name), 'missing mandatory case: ' + name);
    assert(requested.some((name) => !mandatory.includes(name)), 'select at least one additional affected case');
    const include = new Set([...mandatory, ...requested]);
    return { coverage: 'focused', cases: cases.filter((item) => include.has(item.name)),
        requested, omitted: names.filter((name) => !include.has(name)) };
}

function assertCoverage(result) {
    if (!result.status.startsWith('passed-focused')) {
        assert(result.coverage !== 'focused', 'focused coverage requires a focused status');
        return;
    }
    const { coverage, full_integration: full, selected_cases: selected,
        requested_cases: requested, omitted_cases: omitted, skipped } = result;
    assert(coverage === 'focused' && !full, 'invalid focused coverage declaration');
    assert((result.status === 'passed-focused-with-skips') === Boolean(skipped.length), 'focused skip status mismatch');
    assert(selected.length === result.cases && unique(selected), 'invalid focused case count');
    for (const name of mandatory) assert(selected.includes(name), 'missing mandatory case: ' + name);
    assert(requested.some((name) => !mandatory.includes(name)), 'missing affected case');
    for (const name of requested) assert(selected.includes(name), 'requested case not selected: ' + name);
    for (const name of omitted) assert(!selected.includes(name), 'case both selected and omitted: ' + name);
    for (const name of skipped) assert(selected.includes(name), 'skipped case not selected: ' + name);
}

const environmental = [
    [/^ntw2ks-frame-aware-(fixed|resize)-x(86|64)$/, 77, /^WIN2K DPI AWARE SKIP error=[0-9]+\r?$/m],
    [/^ntw2ks-print-frame-x(86|64)$/, 77, /^WIN2K PRINT SKIP no_default_printer\r?$/m],
    [/^ntw2ks-printex-frame-x(86|64)$/, 77, /^WIN2K PRINTEX SKIP no_default_printer\r?$/m],
    [/^scroll-(frame|list|edit)-x(86|64)$/, 77, /^FRAME_VISUAL_SKIP axis=[01] reason=occluded\r?$/m],
    [/^vcl-status-font-alias-(32|64)$/, 2, /^ALIAS_SKIP no_handle_reuse attempts=1200\r?$/m],
];

function caseSkipped(name, code, output) {
    if (code === 2 && output.includes('PRIVATE_DESKTOP_CREATE_FAIL error=5')) return true;
    if (environmental.some(([fixture, expected, marker]) => expected === code && fixture.test(name) && marker.test(output))) {
        return true;
    }
    if (code === 77 && /^vb(5|6)-checklist-dpi144-(32|64)$/.test(name)) {
        const dpi = /^VB_CHECKLIST_144_SKIP dpi=([1-9][0-9]*)\r?$/m.exec(output)?.[1];
        return dpi !== undefined && dpi !== '144';
    }
    return false;
}

module.exports = { mandatory, selectCases, assertCoverage, caseSkipped };

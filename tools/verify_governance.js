const fs = require('node:fs');
const path = require('node:path');
const { strict: assert } = require('node:assert');
const { parseArgs } = require('node:util');

const currentPath = 'docs/states/CURRENT.md';
const queuePath = 'docs/states/QUEUE.md';
const contractPath = 'docs/etc/product-contract.json';
const inventoryPath = 'docs/etc/import/source-inventory.tsv';
const fixed = {
    design: ['GOAL', 'ARCHITECTURE', 'CODING', 'UI', 'ROADMAP'],
    rules: ['EXECUTION', 'ARCHITECTURE', 'CODING', 'DOCUMENT'],
    states: ['CURRENT', 'QUEUE', 'TODO'],
};
const fields = ['Identifier Mode', 'Admission And Approval', 'Objective', 'Non-goals',
    'Reference Baseline', 'Candidate Proposal', 'Files And ABI Surface', 'Applicable Rules',
    'Verification', 'Expected Markers', 'Asset Needs', 'Reporting Requirements',
    'Stop Conditions', 'Exit Criteria', 'Original Owner Request', 'Similar-Issue Sweep'];
const required = ['AGENTS.md', 'README.md', 'CONTRIBUTING.md', 'docs/README.md',
    'docs/etc/README.md', contractPath, 'docs/etc/import/README.md', inventoryPath,
    'docs/etc/operations/source-policy.md', 'docs/proposals/native-style-import.md',
    'docs/history/M0-Td-S1-bootstrap.md', 'assets/README.md',
    ...Object.entries(fixed).flatMap(([group, names]) => names.map((name) => `docs/${group}/${name}.md`))];

const sorted = (values) => JSON.stringify([...values].sort());
const same = (left, right) => sorted(left) === sorted(right);

function readFiles(root, directory = root, files = new Map()) {
    for (const entry of fs.readdirSync(directory, { withFileTypes: true })) {
        const full = path.join(directory, entry.name);
        const name = path.relative(root, full).split(path.sep).join('/');
        if (entry.isDirectory()) {
            if (!['.git', 'build', '.vs'].includes(entry.name.toLowerCase())) readFiles(root, full, files);
        } else if (entry.isFile()) {
            const text = /\.md$/i.test(name) || required.includes(name);
            files.set(name, text ? fs.readFileSync(full, 'utf8').replace(/^\ufeff/, '') : '<file>');
        }
    }
    return files;
}

function checkDocs(files, issues) {
    for (const name of required) {
        if (!files.get(name)?.trim()) issues.push('Missing/empty required file: ' + name);
    }
    const names = [...files.keys()];
    for (const [group, expected] of Object.entries(fixed)) {
        const folder = `docs/${group}/`;
        if (!same(expected.map((name) => folder + name + '.md'), names.filter((name) => name.startsWith(folder)))) {
            issues.push('Invalid fixed file set: ' + group);
        }
    }
    const directories = new Set(names.filter((name) => /^docs\/[^/]+\//.test(name)).map((name) => name.split('/')[1]));
    if (!same(['design', 'etc', 'history', 'proposals', 'rules', 'states'], directories)) {
        issues.push('Invalid docs directory topology');
    }
    const links = new Set(names.map((name) => name.toLowerCase()));
    for (const [name, content] of files) {
        if (!/\.md$/i.test(name)) continue;
        const body = content.replace(/^```[\s\S]*?^```[^\r\n]*/gm, '');
        for (const match of body.matchAll(/\[[^\]]*\]\(([^)]+)\)/g)) {
            const target = match[1].trim();
            if (/^(https?:\/\/|mailto:|#)/i.test(target)) continue;
            const local = target.split('#')[0].replace(/^<|>$/g, '');
            const resolved = path.posix.normalize(path.posix.dirname(name) + '/' + local);
            if (resolved === '..' || resolved.startsWith('../')) issues.push(`Escaping link: ${name} -> ${target}`);
            else if (!links.has(resolved.toLowerCase())) issues.push(`Broken link: ${name} -> ${target}`);
        }
        if (/^## M[1-9][0-9]* .*Packet\s*$/m.test(body)) issues.push('Non-M0 packet: ' + name);
    }
    const queue = files.get(queuePath) ?? '';
    if (/(?<![\p{L}\p{M}\p{N}\p{Pc}])T[0-9]+(?![\p{L}\p{M}\p{N}\p{Pc}])/iu.test(queue)) {
        issues.push('Queue preallocates numeric T');
    }
    for (const name of names) {
        if (/^docs\/proposals\/.*\.md$/.test(name) && !queue.includes('../proposals/' + path.posix.basename(name))) {
            issues.push('Orphan candidate: ' + name);
        }
    }
}

const packetPattern = /^## M0 (Td|T[1-9][0-9]*) S([1-9][0-9]*) Packet[ \t]*\r?$/gm;

function checkPackets(current, issues) {
    const packets = [...current.matchAll(packetPattern)];
    if ([...current.matchAll(/^## .*Packet[ \t]*\r?$/gm)].length !== packets.length) {
        issues.push('Malformed active packet identifier');
    }
    if (packets.length > 1) issues.push('More than one active packet');
    if (!/^- Milestone: M0 \(fixed\)\s*$/m.test(current)) issues.push('Missing fixed M0 state');
    if (!/^- Last allocated T: [0-9]+\s*$/m.test(current)) issues.push('Missing T allocation state');
    if (!/^- Last allocated Td S: [0-9]+\s*$/m.test(current)) issues.push('Missing Td allocation state');
    if (!packets.length && !current.includes('无活动任务包')) issues.push('Idle state must be explicit');
    for (const packet of packets) {
        const [, task, stage] = packet;
        const table = current.slice(packet.index + packet[0].length).split(/^## /m, 1)[0];
        if (!table.includes('| Field | Required record |')) issues.push('Packet table header missing');
        const rows = [...table.matchAll(/^\| ([^|]+) \|[ \t]*(\S[^\r\n]*)\|[ \t]*\r?$/gm)];
        for (const field of fields) {
            if (rows.filter((row) => row[1] === field && row[2].trim()).length !== 1) {
                issues.push('Packet field missing/duplicate: ' + field);
            }
        }
        const mode = /\| Identifier Mode \| (New|Continuation|Corrective|Owner-Reopen|Governance)[；; ]/.exec(table)?.[1];
        if (!mode) issues.push('Invalid identifier mode');
        if (task === 'Td') {
            if (mode !== 'Governance' || !new RegExp(`^- Last allocated Td S: ${stage}\\s*$`, 'm').test(current)) {
                issues.push('Td packet/allocation mismatch');
            }
        } else if (!new RegExp(`^- Last allocated T: ${task.slice(1)}\\s*$`, 'm').test(current)) {
            issues.push('Numeric T packet/allocation mismatch');
        }
    }
}

function checkContract(files, issues) {
    try {
        const contract = JSON.parse(files.get(contractPath));
        const expected = ['run16s-exe|run16s.exe|x64', 'ntwshk-dll|ntwshk32.dll|x86', 'ntwshk-dll|ntwshk64.dll|x64'];
        const themes = ['Win16/Win16.theme', 'Win16/Win16.msstyles', 'Win2K/Win2K.theme', 'Win2K/Win2K.msstyles'];
        const retired = ['demo.exe', 'ntw16s32.dll', 'ntw16s64.dll', 'ntw2ks32.dll', 'ntw2ks64.dll',
            ...themes.map((theme) => 'themes/' + theme)];
        const actual = contract.components.flatMap((component) =>
            component.artifacts.map((artifact) => `${component.id}|${artifact.name}|${artifact.architecture}`));
        if (contract.milestone !== 0 || contract.components.length !== 2 ||
            !same(expected, actual) || !same(themes, contract.themes) || !same(retired, contract.retired)) {
            issues.push('Invalid seven-file product contract or retirement list');
        }
        if (contract.demo.direct !== 'native' || contract.demo.launched !== 'win16' || contract.demo.links_style_dll !== false) {
            issues.push('Invalid demo dual-launch contract');
        }
        if (contract.import_status === 'not-imported' && [...files.keys()].some((name) => name.startsWith('src/'))) {
            issues.push('Source present while import status is not-imported');
        }
    } catch (error) {
        issues.push('Invalid product contract JSON: ' + error.message);
    }
}

function checkInventory(inventory, issues) {
    if (!inventory.startsWith('# source-commit: 5b0b65f66c281050aa4ce1454c6cd31441a6d484')) {
        issues.push('Source inventory missing pinned commit');
    }
    const rows = inventory.split(/\r?\n/).filter((row) => row && !row.startsWith('#'));
    if (!rows.length) issues.push('Empty source inventory');
    const seen = new Set();
    for (const row of rows) {
        const name = /^100[0-7]{3} blob [0-9a-f]{40}\s+[0-9]+\t(.+)$/.exec(row)?.[1];
        if (!name) {
            issues.push('Malformed source row: ' + row);
            continue;
        }
        const folded = name.toLowerCase();
        if (seen.has(folded)) issues.push('Duplicate source path: ' + name);
        seen.add(folded);
    }
}

function validate(files) {
    const issues = [];
    checkDocs(files, issues);
    checkPackets(files.get(currentPath) ?? '', issues);
    checkContract(files, issues);
    checkInventory(files.get(inventoryPath) ?? '', issues);
    return issues;
}

function selfTest(files) {
    const fixture = new Map(files);
    const current = fixture.get(currentPath);
    if (![...current.matchAll(packetPattern)].length) {
        const table = fields.map((field) => `| ${field} | ${field === 'Identifier Mode' ? 'Governance; fixture' : 'fixture'} |`).join('\n');
        fixture.set(currentPath, current.replace(/Last allocated Td S: [0-9]+/, 'Last allocated Td S: 1') +
            '\n## M0 Td S1 Packet\n| Field | Required record |\n| --- | --- |\n' + table + '\n');
    }
    assert.deepEqual(validate(fixture), [], 'SelfTest baseline is invalid');
    const append = (name, line) => (f) => f.set(name, f.get(name) + '\n' + line + '\n');
    const replace = (name, old, replacement) => (f) => f.set(name, f.get(name).replace(old, replacement));
    const cases = [
        ['missing_authority', (f) => f.delete('docs/rules/CODING.md'), 'Missing/empty required file'],
        ['foreign_topology', (f) => f.set('docs/other/file.md', 'foreign'), 'Invalid docs directory topology'],
        ['broken_link', append('README.md', '[bad](missing.md)'), 'Broken link'],
        ['duplicate_packet', append(currentPath, '## M0 Td S999 Packet'), 'More than one active packet'],
        ['malformed_packet', replace(currentPath, packetPattern, '## M0 T0 S0 Packet'), 'Malformed active packet identifier'],
        ['missing_field', replace(currentPath, '| Similar-Issue Sweep |', '| Missing-Field |'), 'Packet field missing/duplicate'],
        ['nonzero_milestone', replace(contractPath, '"milestone": 0', '"milestone": 1'), 'Invalid seven-file product contract'],
        ['wrong_product', replace(contractPath, '"run16s.exe"', '"helper.exe"'), 'Invalid seven-file product contract'],
        ['demo_self_style', replace(contractPath, '"links_style_dll": false', '"links_style_dll": true'), 'Invalid demo dual-launch contract'],
        ['premature_source', (f) => {
            const contract = JSON.parse(f.get(contractPath));
            f.set(contractPath, JSON.stringify({ ...contract, import_status: 'not-imported' }));
            f.set('src/demo-exe/main.c', 'source');
        }, 'Source present while import status is not-imported'],
        ['numbered_queue', append(queuePath, 'T1 reserved'), 'Queue preallocates numeric T'],
        ['orphan_candidate', (f) => f.set('docs/proposals/orphan.md', 'candidate'), 'Orphan candidate'],
        ['wrong_source', (f) => f.set(inventoryPath, '# source-commit: floating'), 'Source inventory missing pinned commit'],
    ];
    for (const [name, mutate, expected] of cases) {
        const changed = new Map(fixture);
        mutate(changed);
        const issues = validate(changed);
        assert(issues.some((issue) => issue.includes(expected)), `SelfTest failed to reject ${name}: ${issues}`);
        console.log('Rejected: ' + name);
    }
    console.log(`SelfTest PASS (${cases.length} rejection cases)`);
}

try {
    const { values } = parseArgs({ options: {
        root: { type: 'string', default: path.resolve(__dirname, '..') },
        'self-test': { type: 'boolean' },
    } });
    const files = readFiles(fs.realpathSync(values.root));
    const issues = validate(files);
    if (issues.length) throw new Error(issues.join('\n'));
    console.log('Governance PASS');
    if (values['self-test']) selfTest(files);
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}

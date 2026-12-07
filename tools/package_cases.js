const fs = require('node:fs');
const path = require('node:path');

function packageCases(locations, fullIntegration) {
    const expand = (value) => value.replace(/\$\{(package|build|source|scratch|node|cmake)\}/g,
        (_, name) => locations[name]);
    const registry = (file) => fs.readFileSync(path.join(__dirname, file), 'utf8').trim().split(/\r?\n/)
        .map((line) => {
            const [name, command, args, markers, seconds = 120] = JSON.parse(line);
            return { name, command: expand(command), arguments: args.map(expand), markers, seconds };
        });
    const cases = registry('package_cases.jsonl');
    if (fullIntegration) cases.push(...registry('package_cases_integration.jsonl'));
    return cases;
}

module.exports = { packageCases };

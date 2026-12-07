const assert = require('node:assert/strict');

const machines = { x86: 0x14c, x64: 0x8664 };

function asciiZ(buffer, offset) {
    const end = buffer.indexOf(0, offset);
    assert(end >= offset, 'unterminated PE string');
    const bytes = buffer.subarray(offset, end);
    assert(bytes.every((byte) => byte < 128), 'non-ASCII PE string');
    return bytes.toString('ascii');
}

class PeImage {
    constructor(raw) {
        this.raw = raw;
        assert.equal(raw.toString('latin1', 0, 2), 'MZ', 'missing MZ');
        const pe = raw.readUInt32LE(60);
        assert.equal(raw.toString('latin1', pe, pe + 4), 'PE\0\0', 'missing PE');
        this.machine = raw.readUInt16LE(pe + 4);
        this.dll = Boolean(raw.readUInt16LE(pe + 22) & 0x2000);
        const optional = pe + 24;
        const magic = raw.readUInt16LE(optional);
        assert((this.machine === machines.x86 && magic === 0x10b) ||
            (this.machine === machines.x64 && magic === 0x20b), 'machine/optional header mismatch');
        this.entry = raw.readUInt32LE(optional + 16);
        this.subsystem = raw.readUInt16LE(optional + 68);
        this.directories = optional + (magic === 0x10b ? 96 : 112);
        const table = optional + raw.readUInt16LE(pe + 20);
        this.directoryCount = raw.readUInt32LE(this.directories - 4);
        assert(this.directories + this.directoryCount * 8 <= table, 'invalid PE directory count');
        this.sections = [];
        for (let i = 0; i < raw.readUInt16LE(pe + 6); i++) {
            const offset = table + i * 40 + 8;
            this.sections.push({
                address: raw.readUInt32LE(offset + 4),
                length: raw.readUInt32LE(offset + 8),
                start: raw.readUInt32LE(offset + 12),
            });
        }
    }

    directory(index) {
        if (index >= this.directoryCount) return { rva: 0, size: 0 };
        return { rva: this.raw.readUInt32LE(this.directories + index * 8),
            size: this.raw.readUInt32LE(this.directories + index * 8 + 4) };
    }

    mapped(rva, length = 1) {
        for (const { address, length: available, start } of this.sections) {
            const delta = rva - address;
            if (delta < 0 || delta >= available || delta + length > available) continue;
            const offset = start + delta;
            assert(offset + length <= this.raw.length, 'PE range exceeds file');
            return offset;
        }
        throw new Error('unmapped PE RVA: ' + rva.toString(16));
    }

    imports() {
        const { rva, size } = this.directory(1);
        if (!rva) return [];
        const names = [];
        for (let current = 0; current + 20 <= size; current += 20) {
            const offset = this.mapped(rva + current, 20);
            if (!this.raw.subarray(offset, offset + 20).some(Boolean)) return names;
            names.push(asciiZ(this.raw, this.mapped(this.raw.readUInt32LE(offset + 12))));
        }
        throw new Error('unterminated PE import table');
    }

    exports() {
        const { rva, size } = this.directory(0);
        const entry = this.mapped(rva, 40);
        const base = this.raw.readUInt32LE(entry + 16);
        const count = this.raw.readUInt32LE(entry + 20);
        const nameCount = this.raw.readUInt32LE(entry + 24);
        const functions = this.mapped(this.raw.readUInt32LE(entry + 28), count * 4);
        const names = this.mapped(this.raw.readUInt32LE(entry + 32), nameCount * 4);
        const ordinals = this.mapped(this.raw.readUInt32LE(entry + 36), nameCount * 2);
        const named = new Map();
        for (let i = 0; i < nameCount; i++) {
            const name = asciiZ(this.raw, this.mapped(this.raw.readUInt32LE(names + i * 4)));
            const ordinal = this.raw.readUInt16LE(ordinals + i * 2);
            assert(ordinal < count && !named.has(name), 'invalid or duplicate PE export name');
            named.set(name, base + ordinal);
        }
        const live = new Set();
        for (let i = 0; i < count; i++) {
            const address = this.raw.readUInt32LE(functions + i * 4);
            if (!address) continue;
            assert(address < rva || address >= rva + size, 'unexpected forwarded export');
            live.add(base + i);
        }
        for (const ordinal of named.values()) assert(live.has(ordinal), 'named PE export is absent');
        return { named, live };
    }

    resource(type, name) {
        const { rva, size } = this.directory(2);
        const base = this.mapped(rva, size);
        const tree = this.raw.subarray(base, base + size);
        const find = (offset, desired) => {
            const count = tree.readUInt16LE(offset + 12) + tree.readUInt16LE(offset + 14);
            for (let index = 0; index < count; index++) {
                const entry = offset + 16 + index * 8;
                const id = tree.readUInt32LE(entry);
                if (desired !== undefined) {
                    if (id & 0x80000000) {
                        const start = id & 0x7fffffff;
                        const end = start + 2 + 2 * tree.readUInt16LE(start);
                        assert(end <= tree.length, 'truncated PE resource name');
                        if (tree.toString('utf16le', start + 2, end) !== desired) continue;
                    } else if (id !== desired) continue;
                }
                return tree.readUInt32LE(entry + 4);
            }
            throw new Error(`missing PE resource ${type}:${name}`);
        };
        const byType = find(0, type);
        assert(byType & 0x80000000, 'invalid PE resource type directory');
        const byName = find(byType & 0x7fffffff, name);
        assert(byName & 0x80000000, 'invalid PE resource name directory');
        const leaf = find(byName & 0x7fffffff);
        assert(!(leaf & 0x80000000), 'invalid PE resource leaf');
        const address = tree.readUInt32LE(leaf);
        const length = tree.readUInt32LE(leaf + 4);
        const start = this.mapped(address, length);
        return this.raw.subarray(start, start + length);
    }
}

function systemCrt(name) {
    const lower = name.toLowerCase();
    return lower === 'msvcrt.dll' || lower === 'ucrtbase.dll' ||
        /^api-ms-win-crt-(conio|convert|environment|filesystem|heap|locale|math|multibyte|private|process|runtime|stdio|string|time|utility)-l1-1-0\.dll$/.test(lower);
}

module.exports = { PeImage, machines, systemCrt };

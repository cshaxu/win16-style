const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { classes, variant, themes } = require('./classic_themes.json');
const legacyPng = require('./legacy_png.json');

const extensionIds = {
    button_group: 1, scroll_metrics: 3, menu_metrics: 7, dialog_metrics: 8,
    dialog_policy: 9, caption_presentation: 10, border_presentation: 11, menu_text: 12,
    separator: 13, thumb: 14, push: 15, control_lines: 16, progress: 17, trackbar: 18,
    header_frame: 19, tab_frame: 20, stock_dialog: 21, menu_bar: 22, native_edge: 23,
    caption_icon: 24, choice_fallback: 25, choice_metrics: 26, updown: 27, updown_mode: 28,
    menu_row: 29, control_font: 30, scroll_repeat: 31, scroll_drag: 32, mdi_inactive: 33,
    frame_scroll: 34, tab_text: 35, menu_font: 36, caption_text_inset: 37,
};

const utf16 = (value) => Buffer.from(value + '\0', 'utf16le');
const padding = (length, alignment) => Buffer.alloc((alignment - length % alignment) % alignment);

function words(values) {
    const bytes = Buffer.alloc(values.length * 4);
    values.forEach((value, i) => bytes.writeUInt32LE(value, i * 4));
    return bytes;
}

function property(name, type, className, part, state, data, resource = 0, declared = data.length) {
    const classId = classes.indexOf(className);
    assert(classId !== -1, 'unknown property class: ' + className);
    return Buffer.concat([
        words([name, type, classId, part, state, resource, 0, declared]),
        data, padding(data.length, 8),
    ]);
}

function extension(version, records) {
    const body = Buffer.concat(records.map(([kind, flags, values]) => {
        const id = extensionIds[kind];
        assert(id && values.every((value) => Number.isInteger(value) && value >= 0 && value <= 255), 'invalid extension: ' + kind);
        const header = Buffer.alloc(8);
        header.writeUInt16LE(id);
        header.writeUInt16LE(flags, 2);
        header.writeUInt32LE(values.length, 4);
        return Buffer.concat([header, Buffer.from(values)]);
    }));
    const header = Buffer.alloc(16);
    header.write('CSTY');
    header.writeUInt16LE(version[0], 4);
    header.writeUInt16LE(version[1], 6);
    header.writeUInt32LE(header.length + body.length, 8);
    header.writeUInt32LE(records.length, 12);
    return Buffer.concat([header, body]);
}

const glyphDirectory = path.join(__dirname, '../../src/lib-win32-style/appearance/win3x/resources');

function glyphTables(header) {
    const text = fs.readFileSync(path.join(glyphDirectory, header + '.h'), 'utf8');
    return new Map(Array.from(text.matchAll(/static const char\s+(\w+)[^=]*=\s*\{([\s\S]*?)\r?\n\};/g),
        ([, name, body]) => [name, Array.from(body.matchAll(/"([0-3]+)"/g), ([, row]) => row)]));
}

function arrows(indexed) {
    const header = Buffer.from([0x53, 0x41, 0x52, 1, indexed ? 1 : 2]);
    if (!indexed) return header;
    const tables = glyphTables('scroll_glyphs');
    const cells = ['', 'd', 'i'].flatMap((state) => ['up', 'dn', 'lf', 'rg'].map((direction) => {
        const name = 'scroll_' + direction + 'arrow' + state;
        const rows = tables.get(name);
        assert(rows?.length === 17 && rows.every((row) => row.length === 17), 'invalid original glyph: ' + name);
        const packed = Buffer.alloc(73);
        [...rows.join('')].forEach((role, i) => { packed[i >>> 2] |= Number(role) << (2 * (i % 4)); });
        return packed;
    }));
    return Buffer.concat([header, ...cells]);
}

function comboArrow(indexed) {
    if (!indexed) return Buffer.alloc(0);
    const rows = glyphTables('combo_glyph').get('combo_arrow');
    assert(rows?.length === 9 && rows.every((row) => row.length === 7), 'invalid original combo arrow');
    return Buffer.concat([Buffer.from('CAR\x01'), Buffer.from(rows.map((row) =>
        [...row].reduce((mask, value, x) => mask | (Number(value === '0') << x), 0)))]);
}

function description(stem, theme) {
    return [
        '[Theme]', 'DisplayName=' + theme.displayName, 'CompatibilityFolder=' + stem, '',
        '[Control Panel\\Desktop]', 'TileWallpaper=0', '',
        '[VisualStyles]', 'Path=' + stem + '.msstyles', 'ColorStyle=' + variant.color, 'Size=' + variant.size, '',
        '[WindowAttachment]', 'Version=1', ...Object.entries(theme.attachment).map(([name, value]) => name + '=' + value), '',
        '[MasterThemeSelector]', 'MTSM=DABJDKT', '',
    ].join('\r\n');
}

function main(stem) {
    assert(Object.hasOwn(themes, stem), 'expected Win16 or Win2K');
    const theme = themes[stem];
    const baseClasses = Buffer.alloc(4 * (classes.length - 3), 255);
    baseClasses.writeUInt32LE(classes.length - 4);
    const files = {
        'cmap.bin': Buffer.concat(classes.map((name) => {
            const data = utf16(name);
            return Buffer.concat([data, padding(data.length, 8)]);
        })),
        'bcmap.bin': baseClasses,
        'vmap.bin': Buffer.concat([variant.record, variant.size, variant.color].map((name) => {
            const data = utf16(name);
            return Buffer.concat([words([data.length / 2]), data, padding(data.length, 4)]);
        })),
        'rmap.bin': property(601, 201, 'documentation', 0, 0, utf16(theme.displayName)),
        'normal.bin': Buffer.concat(theme.normalRecords.map(([name, type, className, part, state, value, size]) =>
            size === undefined ? property(name, type, className, part, state, words([value]))
                : property(name, type, className, part, state, Buffer.alloc(0), value, size))),
        'classic.bin': extension(theme.extensionVersion, theme.extension),
        'fonts.rcinc': ['STRINGTABLE', 'BEGIN', ...Object.entries(theme.fonts).map(([id, face]) => `  ${id} "${face}"`), 'END', ''].join('\n'),
        'arrows.bin': arrows(theme.indexedArrows),
        'combo-arrow.bin': comboArrow(theme.indexedArrows),
        'calendar-font.bin': Buffer.from(theme.calendarFont.length ? [2, ...theme.calendarFont] : []),
        [stem + '.theme']: description(stem, theme),
    };
    for (const [name, data] of Object.entries(files)) fs.writeFileSync(name, data);
    if (theme.indexedArrows) {
        for (const [name, base64] of Object.entries(legacyPng)) fs.writeFileSync(name, Buffer.from(base64, 'base64'));
    }
}

try {
    assert.equal(process.argv.length, 3, 'expected one classic theme name');
    main(process.argv[2]);
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}

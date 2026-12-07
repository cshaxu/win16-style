const fs = require('node:fs');

function setPackageProgress(name, value) {
    const flags = fs.existsSync(name) ? 'r+' : 'wx';
    const bytes = Buffer.from(JSON.stringify(value, null, 2) + '\n');
    let file;
    try {
        file = fs.openSync(name, flags);
        // Opening with truncation can empty a file before a Windows byte lock rejects the write.
        fs.writeFileSync(file, bytes);
        fs.ftruncateSync(file, bytes.length);
    } catch (error) {
        if (error.code === 'EBUSY') return false;
        throw error;
    } finally {
        if (file !== undefined) fs.closeSync(file);
    }
    return true;
}

module.exports = { setPackageProgress };

#include "mrtarchive.h"

#include <QDataStream>
#include <QDateTime>
#include <QDebug>
#include <zlib.h>

// ===== CRC32 via zlib =====

quint32 MrtArchive::crc32(const QByteArray &data)
{
    return ::crc32(0L,
        reinterpret_cast<const Bytef *>(data.constData()),
        static_cast<uInt>(data.size()));
}

quint16 MrtArchive::dosTime()
{
    QDateTime now = QDateTime::currentDateTime();
    return static_cast<quint16>((now.time().hour() << 11) |
                                 (now.time().minute() << 5) |
                                 (now.time().second() >> 1));
}

quint16 MrtArchive::dosDate()
{
    QDateTime now = QDateTime::currentDateTime();
    return static_cast<quint16>(((now.date().year() - 1980) << 9) |
                                 (now.date().month() << 5) |
                                 now.date().day());
}

// ===== READ =====

namespace {

constexpr quint32 kMaxEntryBytes = 64u * 1024u * 1024u;

// Theme archives are user-supplied: never let an entry name escape the
// directory it is extracted into.
bool isSafeEntryName(const QString &name)
{
    if (name.isEmpty() || name.startsWith(QLatin1Char('/')) || name.contains(QLatin1Char('\\')))
        return false;
    return !name.split(QLatin1Char('/')).contains(QStringLiteral(".."));
}

// Raw deflate payload (method 8): zlib inflate without the zlib/gzip header.
bool inflateRaw(const QByteArray &input, quint32 expectedSize, QByteArray *out)
{
    if (expectedSize > kMaxEntryBytes)
        return false;
    if (expectedSize == 0) {
        out->clear();
        return true;
    }

    QByteArray buffer;
    buffer.resize(static_cast<int>(expectedSize));

    z_stream zs{};
    if (inflateInit2(&zs, -MAX_WBITS) != Z_OK)
        return false;
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input.constData()));
    zs.avail_in = static_cast<uInt>(input.size());
    zs.next_out = reinterpret_cast<Bytef *>(buffer.data());
    zs.avail_out = static_cast<uInt>(buffer.size());

    const int rc = inflate(&zs, Z_FINISH);
    const uLong produced = zs.total_out;
    inflateEnd(&zs);

    if (rc != Z_STREAM_END || produced != expectedSize)
        return false;

    *out = buffer;
    return true;
}

} // namespace

QList<MrtArchiveEntry> MrtArchive::read(const QString &filePath)
{
    QList<MrtArchiveEntry> entries;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "[MRT] READ FAILED: cannot open" << filePath;
        return entries;
    }

    const QByteArray fullData = file.readAll();
    file.close();
    qDebug() << "[MRT] read:" << filePath << "size:" << fullData.size();

    if (fullData.size() < 22) {
        qDebug() << "[MRT] file too small (< 22 bytes), not a ZIP";
        return entries;
    }

    int eocdPos = -1;
    for (int i = fullData.size() - 22; i >= 0; i--) {
        if (fullData[i] == 0x50 && fullData[i + 1] == 0x4b &&
            fullData[i + 2] == 0x05 && fullData[i + 3] == 0x06) {
            eocdPos = i;
            break;
        }
    }
    if (eocdPos < 0) {
        qDebug() << "[MRT] EOCD not found, not a valid ZIP";
        return entries;
    }

    quint16 entryCount = 0;
    quint32 centralDirSize = 0;
    quint32 centralDirOffset = 0;
    memcpy(&entryCount, fullData.constData() + eocdPos + 10, 2);
    memcpy(&centralDirSize, fullData.constData() + eocdPos + 12, 4);
    memcpy(&centralDirOffset, fullData.constData() + eocdPos + 16, 4);
    qDebug() << "[MRT] EOCD at" << eocdPos << "entries:" << entryCount
             << "centralDir:" << centralDirSize << "@" << centralDirOffset;

    if (centralDirOffset > static_cast<quint32>(fullData.size())
        || centralDirSize > static_cast<quint32>(fullData.size()) - centralDirOffset) {
        qDebug() << "[MRT] central directory out of bounds";
        return entries;
    }

    int pos = static_cast<int>(centralDirOffset);
    for (quint16 i = 0; i < entryCount; ++i) {
        if (pos + 46 > fullData.size()) {
            qDebug() << "[MRT] truncated central directory";
            break;
        }

        quint32 sig = 0;
        memcpy(&sig, fullData.constData() + pos, 4);
        if (sig != CENTRAL_HEADER_SIG) {
            qDebug() << "[MRT] bad central header signature";
            break;
        }

        quint16 method = 0;
        quint32 crc = 0;
        quint32 compSize = 0;
        quint32 uncompSize = 0;
        quint16 nameLen = 0;
        quint16 extraLen = 0;
        quint16 commentLen = 0;
        quint32 localOffset = 0;
        memcpy(&method, fullData.constData() + pos + 10, 2);
        memcpy(&crc, fullData.constData() + pos + 16, 4);
        memcpy(&compSize, fullData.constData() + pos + 20, 4);
        memcpy(&uncompSize, fullData.constData() + pos + 24, 4);
        memcpy(&nameLen, fullData.constData() + pos + 28, 2);
        memcpy(&extraLen, fullData.constData() + pos + 30, 2);
        memcpy(&commentLen, fullData.constData() + pos + 32, 2);
        memcpy(&localOffset, fullData.constData() + pos + 42, 4);

        if (pos + 46 + nameLen + extraLen + commentLen > fullData.size()) {
            qDebug() << "[MRT] truncated central directory entry";
            break;
        }
        const QString name = QString::fromUtf8(fullData.constData() + pos + 46, nameLen);
        pos += 46 + nameLen + extraLen + commentLen;

        if (localOffset + 30 > static_cast<quint32>(fullData.size())) {
            qDebug() << "[MRT] local header out of bounds:" << name;
            continue;
        }

        quint16 lNameLen = 0;
        quint16 lExtraLen = 0;
        memcpy(&lNameLen, fullData.constData() + localOffset + 26, 2);
        memcpy(&lExtraLen, fullData.constData() + localOffset + 28, 2);
        const qint64 dataOffset = static_cast<qint64>(localOffset) + 30 + lNameLen + lExtraLen;
        if (dataOffset < 0 || dataOffset + compSize > static_cast<qint64>(fullData.size())) {
            qDebug() << "[MRT] data out of bounds:" << name;
            continue;
        }

        // Sizes and CRC come from the central directory: local headers are
        // zeroed when the writer used a data descriptor (flag bit 3).
        const QByteArray raw =
            fullData.mid(static_cast<int>(dataOffset), static_cast<int>(compSize));
        QByteArray data;
        if (method == 0) {
            data = raw;
        } else if (method == 8) {
            if (!inflateRaw(raw, uncompSize, &data)) {
                qDebug() << "[MRT] cannot inflate" << name;
                continue;
            }
        } else {
            qDebug() << "[MRT] unsupported compression method" << method << "for" << name;
            continue;
        }

        if (static_cast<quint32>(data.size()) != uncompSize || crc32(data) != crc) {
            qDebug() << "[MRT] CRC/size mismatch for" << name << "— skipped";
            continue;
        }
        if (!isSafeEntryName(name)) {
            qDebug() << "[MRT] unsafe entry name skipped:" << name;
            continue;
        }

        entries.append({name, data});
        qDebug() << "[MRT]   entry:" << name << "size:" << data.size();
    }

    qDebug() << "[MRT] read OK:" << entries.size() << "entries";
    return entries;
}

QByteArray MrtArchive::readSingle(const QString &filePath, const QString &entryName)
{
    QList<MrtArchiveEntry> entries = read(filePath);
    for (const auto &e : entries) {
        if (e.name == entryName)
            return e.data;
    }
    return {};
}

// ===== WRITE =====

bool MrtArchive::write(const QString &filePath, const QList<MrtArchiveEntry> &entries)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        qDebug() << "[MRT] WRITE FAILED: cannot open" << filePath;
        return false;
    }

    QByteArray centralDir;
    quint32 offset = 0;
    quint16 dosDate_ = dosDate();
    quint16 dosTime_ = dosTime();

    QByteArray fileData;

    qDebug() << "[MRT] write:" << filePath << "entries:" << entries.size();

    for (const auto &entry : entries) {
        QByteArray nameBytes = entry.name.toUtf8();
        quint16 nameLen = static_cast<quint16>(nameBytes.size());
        quint32 size = static_cast<quint32>(entry.data.size());
        quint32 crc = crc32(entry.data);
        qDebug() << "[MRT] entry:" << entry.name << "size:" << size << "crc:" << crc;

        // ===== Local file header (30 + name) =====
        // ZIP local header layout:
        //   0-3: signature  |  4-5: version  |  6-7: flags  |  8-9: comp method
        //  10-11: time  |  12-13: date  |  14-17: crc  |  18-21: csize  |  22-25: usize
        //  26-27: nameLen  |  28-29: extraLen  |  30+: name
        QByteArray localHeader(30 + nameLen, '\0');
        quint32 sig = LOCAL_HEADER_SIG;
        memcpy(localHeader.data() + 0,  &sig, 4);
        quint16 version = 20;
        memcpy(localHeader.data() + 4,  &version, 2);
        // offset 6-7 flags = 0 (\0-init = STORED)
        // offset 8-9 comp method = 0 (\0-init = STORED)
        memcpy(localHeader.data() + 10, &dosTime_, 2);
        memcpy(localHeader.data() + 12, &dosDate_, 2);
        memcpy(localHeader.data() + 14, &crc, 4);
        memcpy(localHeader.data() + 18, &size, 4);
        memcpy(localHeader.data() + 22, &size, 4);
        memcpy(localHeader.data() + 26, &nameLen, 2);
        // offset 28-29 extraLen = 0 (\0-init)
        memcpy(localHeader.data() + 30, nameBytes.constData(), nameLen);

        fileData.append(localHeader);
        fileData.append(entry.data);

        // ===== Central directory entry (46 + name) =====
        // ZIP central dir layout:
        //   0-3: signature  |  4-5: ver made  |  6-7: ver need  |  8-9: flags
        //  10-11: comp method  |  12-13: time  |  14-15: date  |  16-19: crc
        //  20-23: csize  |  24-27: usize  |  28-29: nameLen  |  30-31: extraLen
        //  32-33: commentLen  |  34-35: disk  |  36-37: intAttr  |  38-41: extAttr
        //  42-45: localOffset  |  46+: name
        QByteArray centralEntry(46 + nameLen, '\0');
        sig = CENTRAL_HEADER_SIG;
        memcpy(centralEntry.data() + 0,  &sig, 4);
        version = 20;
        quint16 versionMadeBy = (3 << 8) | 20; // Unix host, ZIP 2.0
        memcpy(centralEntry.data() + 4,  &versionMadeBy, 2);
        memcpy(centralEntry.data() + 6,  &version, 2);
        // offset 8-9 flags = 0
        // offset 10-11 comp method = 0 (\0-init = STORED)
        memcpy(centralEntry.data() + 12, &dosTime_, 2);  // was bug: wrote to offset 10
        memcpy(centralEntry.data() + 14, &dosDate_, 2);  // was bug: wrote to offset 12
        memcpy(centralEntry.data() + 16, &crc, 4);
        memcpy(centralEntry.data() + 20, &size, 4);
        memcpy(centralEntry.data() + 24, &size, 4);
        memcpy(centralEntry.data() + 28, &nameLen, 2);
        memcpy(centralEntry.data() + 42, &offset, 4);
        memcpy(centralEntry.data() + 46, nameBytes.constData(), nameLen);

        centralDir.append(centralEntry);
        offset += static_cast<quint32>(localHeader.size() + entry.data.size());
    }

    // ===== End of central directory (22) =====
    QByteArray eocd(22, '\0');
    quint32 eocdSig = EOCD_SIG;
    memcpy(eocd.data() + 0,  &eocdSig, 4);
    quint16 numEntries = static_cast<quint16>(entries.size());
    memcpy(eocd.data() + 8,  &numEntries, 2);
    memcpy(eocd.data() + 10, &numEntries, 2);
    quint32 cdSize = static_cast<quint32>(centralDir.size());
    quint32 cdOffset = offset;
    memcpy(eocd.data() + 12, &cdSize, 4);
    memcpy(eocd.data() + 16, &cdOffset, 4);

    // Write everything
    file.write(fileData);
    file.write(centralDir);
    file.write(eocd);
    file.close();

    qDebug() << "[MRT] wrote" << fileData.size() + centralDir.size() + eocd.size() << "bytes, entries:" << entries.size() << "cdOffset:" << cdOffset;

    return true;
}

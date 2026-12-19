#include <QtTest>

#include <QTemporaryDir>
#include <zlib.h>

#include "mrtarchive.h"

namespace {

constexpr quint32 kLocalSig = 0x04034b50;
constexpr quint32 kCentralSig = 0x02014b50;
constexpr quint32 kEocdSig = 0x06054b50;
constexpr quint32 kDescriptorSig = 0x08074b50;

void put16(QByteArray &out, quint16 value)
{
    out.append(static_cast<char>(value & 0xff));
    out.append(static_cast<char>((value >> 8) & 0xff));
}

void put32(QByteArray &out, quint32 value)
{
    for (int shift = 0; shift < 32; shift += 8)
        out.append(static_cast<char>((value >> shift) & 0xff));
}

quint32 crcOf(const QByteArray &data)
{
    return ::crc32(0L, reinterpret_cast<const Bytef *>(data.constData()),
                   static_cast<uInt>(data.size()));
}

QByteArray deflateRaw(const QByteArray &in)
{
    z_stream zs{};
    if (deflateInit2(&zs, Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8,
                     Z_DEFAULT_STRATEGY) != Z_OK)
        return {};

    QByteArray out(static_cast<int>(compressBound(static_cast<uLong>(in.size()))), '\0');
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.constData()));
    zs.avail_in = static_cast<uInt>(in.size());
    zs.next_out = reinterpret_cast<Bytef *>(out.data());
    zs.avail_out = static_cast<uInt>(out.size());

    const int rc = deflate(&zs, Z_FINISH);
    const uLong produced = zs.total_out;
    deflateEnd(&zs);

    if (rc != Z_STREAM_END)
        return {};
    out.resize(static_cast<int>(produced));
    return out;
}

struct Entry {
    QByteArray name;
    QByteArray data;
    quint16 method = 0;   // 0 = stored, 8 = deflate
};

/// Hand-built zip, so the tests can produce the layouts a real archiver
/// writes but MrtArchive::write never does: deflate, data descriptors and
/// hostile entry names.
QByteArray buildZip(const QList<Entry> &entries, bool dataDescriptor)
{
    QByteArray out;
    QByteArray central;

    for (const Entry &e : entries) {
        const QByteArray payload = e.method == 8 ? deflateRaw(e.data) : e.data;
        const quint32 crc = crcOf(e.data);
        const quint32 offset = static_cast<quint32>(out.size());
        const quint16 flags = dataDescriptor ? 0x0008 : 0x0000;

        put32(out, kLocalSig);
        put16(out, 20);
        put16(out, flags);
        put16(out, e.method);
        put16(out, 0);                       // mod time
        put16(out, 0);                       // mod date
        put32(out, dataDescriptor ? 0 : crc);
        put32(out, dataDescriptor ? 0 : static_cast<quint32>(payload.size()));
        put32(out, dataDescriptor ? 0 : static_cast<quint32>(e.data.size()));
        put16(out, static_cast<quint16>(e.name.size()));
        put16(out, 0);                       // extra
        out.append(e.name);
        out.append(payload);

        if (dataDescriptor) {
            put32(out, kDescriptorSig);
            put32(out, crc);
            put32(out, static_cast<quint32>(payload.size()));
            put32(out, static_cast<quint32>(e.data.size()));
        }

        put32(central, kCentralSig);
        put16(central, 20);                  // version made by
        put16(central, 20);                  // version needed
        put16(central, flags);
        put16(central, e.method);
        put16(central, 0);
        put16(central, 0);
        put32(central, crc);
        put32(central, static_cast<quint32>(payload.size()));
        put32(central, static_cast<quint32>(e.data.size()));
        put16(central, static_cast<quint16>(e.name.size()));
        put16(central, 0);                   // extra
        put16(central, 0);                   // comment
        put16(central, 0);                   // disk
        put16(central, 0);                   // internal attrs
        put32(central, 0);                   // external attrs
        put32(central, offset);
        central.append(e.name);
    }

    const quint32 centralOffset = static_cast<quint32>(out.size());
    out.append(central);

    put32(out, kEocdSig);
    put16(out, 0);                           // this disk
    put16(out, 0);                           // central dir disk
    put16(out, static_cast<quint16>(entries.size()));
    put16(out, static_cast<quint16>(entries.size()));
    put32(out, static_cast<quint32>(central.size()));
    put32(out, centralOffset);
    put16(out, 0);                           // comment length
    return out;
}

} // namespace

class TestMrtArchive : public QObject {
    Q_OBJECT
private slots:
    void roundTripsStoredEntries();
    void readsDeflatedEntries();
    void readsDataDescriptorEntries();
    void rejectsCorruptPayload();
    void rejectsUnsafeEntryNames();
    void rejectsUnknownCompression();
    void readSingleReturnsPayload();
};

void TestMrtArchive::roundTripsStoredEntries()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("theme.zip"));

    const QList<MrtArchiveEntry> written{
        {QStringLiteral("theme.json"), QByteArrayLiteral("{\"name\":\"Café\"}")},
        {QStringLiteral("fonts/Poppins.ttf"), QByteArray(1024, '\x42')},
        {QStringLiteral("preview.png"), QByteArrayLiteral("\x89PNG\r\n\x1a\n")},
    };
    QVERIFY(MrtArchive::write(path, written));

    const QList<MrtArchiveEntry> read = MrtArchive::read(path);
    QCOMPARE(read.size(), written.size());
    for (int i = 0; i < written.size(); ++i) {
        QCOMPARE(read.at(i).name, written.at(i).name);
        QCOMPARE(read.at(i).data, written.at(i).data);
    }
}

void TestMrtArchive::readsDeflatedEntries()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("deflated.zip"));

    const QByteArray payload = QByteArray(4096, 'a') + QByteArrayLiteral("tail");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(buildZip({{QByteArrayLiteral("theme.json"), payload, 8}}, false));
    file.close();

    const QList<MrtArchiveEntry> read = MrtArchive::read(path);
    QCOMPARE(read.size(), 1);
    QCOMPARE(read.at(0).name, QStringLiteral("theme.json"));
    QCOMPARE(read.at(0).data, payload);
}

void TestMrtArchive::readsDataDescriptorEntries()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("descriptor.zip"));

    const QByteArray payload = QByteArrayLiteral("{\"name\":\"written with a data descriptor\"}");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(buildZip({{QByteArrayLiteral("theme.json"), payload, 8}}, true));
    file.close();

    const QList<MrtArchiveEntry> read = MrtArchive::read(path);
    QCOMPARE(read.size(), 1);
    QCOMPARE(read.at(0).data, payload);
}

void TestMrtArchive::rejectsCorruptPayload()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("corrupt.zip"));

    const QByteArray name = QByteArrayLiteral("theme.json");
    const QByteArray payload = QByteArrayLiteral("{\"name\":\"original\"}");
    QByteArray zip = buildZip({{name, payload, 0}}, false);
    // Flip one payload byte: the stored CRC no longer matches.
    const int payloadStart = 30 + name.size();
    zip[payloadStart + 3] = static_cast<char>(zip.at(payloadStart + 3) ^ 0x20);

    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(zip);
    file.close();

    QVERIFY(MrtArchive::read(path).isEmpty());
}

void TestMrtArchive::rejectsUnsafeEntryNames()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("unsafe.zip"));

    const QByteArray payload = QByteArrayLiteral("x");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(buildZip({
        {QByteArrayLiteral("../escape.txt"), payload, 0},
        {QByteArrayLiteral("fonts/../../escape.ttf"), payload, 0},
        {QByteArrayLiteral("/absolute.txt"), payload, 0},
        {QByteArrayLiteral("fonts/ok.ttf"), payload, 0},
    }, false));
    file.close();

    const QList<MrtArchiveEntry> read = MrtArchive::read(path);
    QCOMPARE(read.size(), 1);
    QCOMPARE(read.at(0).name, QStringLiteral("fonts/ok.ttf"));
}

void TestMrtArchive::rejectsUnknownCompression()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("bzip2.zip"));

    // Method 12 (bzip2) is not supported by the reader.
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(buildZip({{QByteArrayLiteral("theme.json"), QByteArrayLiteral("data"), 12}}, false));
    file.close();

    QVERIFY(MrtArchive::read(path).isEmpty());
}

void TestMrtArchive::readSingleReturnsPayload()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("single.zip"));

    QVERIFY(MrtArchive::write(path, {
        {QStringLiteral("theme.json"), QByteArrayLiteral("{}")},
        {QStringLiteral("preview.png"), QByteArrayLiteral("png")},
    }));

    QCOMPARE(MrtArchive::readSingle(path, QStringLiteral("preview.png")), QByteArrayLiteral("png"));
    QVERIFY(MrtArchive::readSingle(path, QStringLiteral("missing.png")).isEmpty());
}

QTEST_GUILESS_MAIN(TestMrtArchive)
#include "tst_mrtarchive.moc"

// Base utilities (P2): byte_format, clipboard_data, BinaryClipboard, app_paths, NotificationCenter.
// Test items are listed in test/README.md.

#include <QAbstractItemModelTester>
#include <QDir>
#include <QMimeData>
#include <QSignalSpy>
#include <QtTest>

#include "base/apppaths.h"
#include "base/binaryclipboard.h"
#include "base/byteformat.h"
#include "base/clipboarddata.h"
#include "model/notifications.h"
#include "support/testsupport.h"

namespace {
    QString textAt(const NotificationCenter& center, int row) {
        return center.data(center.index(row), NotificationCenter::TextRole).toString();
    }
    QString levelAt(const NotificationCenter& center, int row) {
        return center.data(center.index(row), NotificationCenter::LevelRole).toString();
    }
}  // namespace

class TstBase : public QObject {
    Q_OBJECT

   private slots:
    void byteFormat_size_data() {
        QTest::addColumn<quint64>("bytes");
        QTest::addColumn<QString>("expected");
        QTest::newRow("zero") << quint64{0} << QStringLiteral("0 B");
        QTest::newRow("below KB") << quint64{1023} << QStringLiteral("1023 B");
        QTest::newRow("one KB") << quint64{1024} << QStringLiteral("1.0 KB");
        QTest::newRow("fraction KB") << quint64{1536} << QStringLiteral("1.5 KB");
        QTest::newRow("one MB") << quint64{1024} * 1024 << QStringLiteral("1.0 MB");
        QTest::newRow("one GB") << quint64{1024} * 1024 * 1024 << QStringLiteral("1.0 GB");
        QTest::newRow("large GB") << quint64{5} * 1024 * 1024 * 1024 * 1024 << QStringLiteral("5120.0 GB");
    }
    void byteFormat_size() {
        QFETCH(quint64, bytes);
        QFETCH(QString, expected);
        QCOMPARE(byte_format::size(bytes), expected);
    }

    void byteFormat_hex() {
        const std::string bytes("\x00\x2b\xff\x0a", 4);
        QCOMPARE(byte_format::hex(bytes), std::string("00 2B FF 0A"));
        QCOMPARE(byte_format::hex(bytes, false), std::string("00 2b ff 0a"));
        QCOMPARE(byte_format::hex(bytes, true, '\0'), std::string("002BFF0A"));
        QCOMPARE(byte_format::hex({}), std::string());
    }

    void byteFormat_parseHex_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("valid");
        QTest::addColumn<QByteArray>("expected");
        QTest::newRow("spaced") << QStringLiteral("00 2B FF") << true << QByteArray("\x00\x2b\xff", 3);
        QTest::newRow("compact lower") << QStringLiteral("0a0b") << true << QByteArray("\x0a\x0b", 2);
        QTest::newRow("newlines") << QStringLiteral("01\n02\t03") << true << QByteArray("\x01\x02\x03", 3);
        QTest::newRow("empty") << QString() << false << QByteArray();
        QTest::newRow("whitespace only") << QStringLiteral("  \n") << false << QByteArray();
        QTest::newRow("odd digits") << QStringLiteral("ABC") << false << QByteArray();
        QTest::newRow("non hex letter") << QStringLiteral("0G") << false << QByteArray();
        QTest::newRow("punctuation") << QStringLiteral("0A-0B") << false << QByteArray();
        QTest::newRow("non ascii") << QStringLiteral("0é") << false << QByteArray();
    }
    void byteFormat_parseHex() {
        QFETCH(QString, text);
        QFETCH(bool, valid);
        QFETCH(QByteArray, expected);
        const auto parsed = byte_format::parseHex(text);
        QCOMPARE(parsed.has_value(), valid);
        if (valid) QCOMPARE(*parsed, expected);
    }

    void byteFormat_hexRoundTrip() {
        QByteArray all;
        for (int value = 0; value < 256; ++value) all.append(static_cast<char>(value));
        const std::string text = byte_format::hex(std::string_view(all.constData(), static_cast<std::size_t>(all.size())));
        const auto parsed = byte_format::parseHex(QString::fromStdString(text));
        QVERIFY(parsed.has_value());
        QCOMPARE(*parsed, all);
    }

    void clipboardData_mimePayload() {
        const QByteArray raw("\x01\x02\x00\xff", 4);
        QMimeData mime;
        clipboard_data::writeMcstructure(mime, raw);
        QCOMPARE(clipboard_data::readMcstructure(&mime), raw);
        // Each payload kind has its own MIME type and text prefix.
        QVERIFY(clipboard_data::readRegion(&mime).isEmpty());
        QVERIFY(clipboard_data::readNbtTag(&mime).isEmpty());

        QMimeData region;
        clipboard_data::writeRegion(region, raw);
        QCOMPARE(clipboard_data::readRegion(&region), raw);

        QMimeData nbt;
        clipboard_data::writeNbtTag(nbt, raw);
        QCOMPARE(clipboard_data::readNbtTag(&nbt), raw);

        QVERIFY(clipboard_data::readMcstructure(nullptr).isEmpty());
    }

    void clipboardData_textFallback() {
        const QByteArray raw("structure bytes");
        QMimeData text_only;
        text_only.setText(QString::fromLatin1(clipboard_data::MCSTRUCTURE_TEXT_PREFIX) + QString::fromLatin1(raw.toBase64()));
        QCOMPARE(clipboard_data::readMcstructure(&text_only), raw);

        QMimeData wrong_prefix;
        wrong_prefix.setText(QString::fromLatin1(clipboard_data::NBT_TAG_TEXT_PREFIX) + QString::fromLatin1(raw.toBase64()));
        QVERIFY(clipboard_data::readMcstructure(&wrong_prefix).isEmpty());

        QMimeData bad_base64;
        bad_base64.setText(QString::fromLatin1(clipboard_data::MCSTRUCTURE_TEXT_PREFIX) + QStringLiteral("!!not base64!!"));
        QVERIFY(clipboard_data::readMcstructure(&bad_base64).isEmpty());
    }

    void binaryClipboard_roundTrip() {
        auto clipboard = BinaryClipboard::create();
        QVERIFY(clipboard);
        const QByteArray raw("\x0a\x00\x00\x00", 4);
        for (const auto kind : {BinaryClipboard::PayloadKind::ChunkRegion, BinaryClipboard::PayloadKind::Mcstructure,
                                BinaryClipboard::PayloadKind::NbtTag}) {
            QVERIFY(clipboard->write(kind, raw));
            QCOMPARE(clipboard->read(kind), raw);
        }
        // The last write was an NBT tag; other kinds must not read it.
        QVERIFY(clipboard->read(BinaryClipboard::PayloadKind::Mcstructure).isEmpty());
        QVERIFY(clipboard->read(BinaryClipboard::PayloadKind::ChunkRegion).isEmpty());
    }

    void binaryClipboard_rejectsEmpty() {
        auto clipboard = BinaryClipboard::create();
        QVERIFY(!clipboard->write(BinaryClipboard::PayloadKind::Mcstructure, {}));
    }

    void appPaths_testMode() {
        // testsupport redirects QStandardPaths; app paths must follow it.
        const QString config_root = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QVERIFY(QStandardPaths::isTestModeEnabled());
        QCOMPARE(app_paths::configDirectory(), config_root);
        QVERIFY(QDir(app_paths::configDirectory()).exists());
        QCOMPARE(app_paths::configFile(), config_root + QStringLiteral("/config.ini"));
        QCOMPARE(app_paths::recentFile(), config_root + QStringLiteral("/recent.ini"));
        QVERIFY(QDir(app_paths::logDirectory()).exists());
        QVERIFY(app_paths::logDirectory().startsWith(app_paths::cacheDirectory()));
    }

    void notifications_post() {
        NotificationCenter center(nullptr);
        QAbstractItemModelTester tester(&center, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy count_spy(&center, &NotificationCenter::countChanged);

        center.info(QStringLiteral("Saved"), QStringLiteral("World A"), QStringLiteral("detail"));
        center.error(QStringLiteral("Failed"));
        QCOMPARE(center.count(), 2);
        QCOMPARE(count_spy.count(), 2);
        // Oldest first: the newest message is the last row.
        QCOMPARE(textAt(center, 0), QStringLiteral("Saved"));
        QCOMPARE(levelAt(center, 0), QStringLiteral("info"));
        QCOMPARE(center.data(center.index(0), NotificationCenter::SourceRole).toString(), QStringLiteral("World A"));
        QCOMPARE(center.data(center.index(0), NotificationCenter::DetailRole).toString(), QStringLiteral("detail"));
        QCOMPARE(center.data(center.index(0), NotificationCenter::StickyRole).toBool(), false);
        QCOMPARE(levelAt(center, 1), QStringLiteral("error"));
        QCOMPARE(center.data(center.index(1), NotificationCenter::StickyRole).toBool(), true);
        QVERIFY(center.data(center.index(0), NotificationCenter::IdRole).toULongLong() !=
                center.data(center.index(1), NotificationCenter::IdRole).toULongLong());
    }

    void notifications_ignoresEmpty() {
        NotificationCenter center(nullptr);
        center.error(QString());
        QCOMPARE(center.count(), 0);
    }

    void notifications_foldRepeats() {
        NotificationCenter center(nullptr);
        center.warning(QStringLiteral("Disk full"));
        center.warning(QStringLiteral("Disk full"));
        center.warning(QStringLiteral("Disk full"));
        QCOMPARE(center.count(), 1);
        QCOMPARE(center.data(center.index(0), NotificationCenter::RepeatRole).toInt(), 3);

        // A different source or level is a different message.
        center.warning(QStringLiteral("Disk full"), QStringLiteral("World B"));
        center.error(QStringLiteral("Disk full"), QStringLiteral("World B"));
        QCOMPARE(center.count(), 3);

        // Only the newest entry folds repeats.
        center.warning(QStringLiteral("Disk full"));
        QCOMPARE(center.count(), 4);
    }

    void notifications_dismiss() {
        NotificationCenter center(nullptr);
        QAbstractItemModelTester tester(&center, QAbstractItemModelTester::FailureReportingMode::QtTest);
        center.error(QStringLiteral("first"));
        center.error(QStringLiteral("second"));
        center.error(QStringLiteral("third"));
        const auto second_id = center.data(center.index(1), NotificationCenter::IdRole).toULongLong();

        center.dismiss(second_id);
        QCOMPARE(center.count(), 2);
        QCOMPARE(textAt(center, 0), QStringLiteral("first"));
        QCOMPARE(textAt(center, 1), QStringLiteral("third"));

        center.dismiss(second_id);  // unknown id is ignored
        QCOMPARE(center.count(), 2);

        center.dismissAll();
        QCOMPARE(center.count(), 0);
    }

    void notifications_maxEntries() {
        NotificationCenter center(nullptr);
        center.setMaxEntries(3);
        center.error(QStringLiteral("error 1"));
        center.info(QStringLiteral("info 1"));
        center.error(QStringLiteral("error 2"));
        center.info(QStringLiteral("info 2"));
        // The expiring info is dropped before the older sticky error.
        QCOMPARE(center.count(), 3);
        QCOMPARE(textAt(center, 0), QStringLiteral("error 1"));
        QCOMPARE(textAt(center, 1), QStringLiteral("error 2"));
        QCOMPARE(textAt(center, 2), QStringLiteral("info 2"));

        // Lowering the cap trims immediately; with only errors left, the oldest goes.
        center.setMaxEntries(1);
        QCOMPARE(center.count(), 1);
        center.error(QStringLiteral("error 3"));
        QCOMPARE(center.count(), 1);
        QCOMPARE(textAt(center, 0), QStringLiteral("error 3"));
    }

    void notifications_expiry() {
        NotificationCenter center(nullptr);
        center.setAutoDismissMs(50, 50);
        center.info(QStringLiteral("info"));
        center.warning(QStringLiteral("warning"));
        center.error(QStringLiteral("error"));
        QCOMPARE(center.count(), 3);
        // Info and warning expire on their own; errors wait for the user.
        QTRY_COMPARE_WITH_TIMEOUT(center.count(), 1, 3000);
        QCOMPARE(levelAt(center, 0), QStringLiteral("error"));
    }
    void logModel() { QSKIP("Not implemented"); }
    void worldListModel() { QSKIP("Not implemented"); }
};

QTEST_MAIN(TstBase)
#include "tst_base.moc"

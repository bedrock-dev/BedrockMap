// Data management (P1): DataManagerSession / DataKey* / DataValueHexModel.
// Test items are listed in test/README.md.

#include <QtTest>
#include <leveldb/write_batch.h>

#include "bedrock_level.h"
#include "controller/datamanagersession.h"
#include "support/testsupport.h"
#include "support/testworld.h"

namespace {
    constexpr int kTimeoutMs = 5000;
}

class TstDataManager : public QObject {
    Q_OBJECT

   private slots:
    void keyIndex_build() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.putRaw("map_1", "map"));
        QVERIFY(world.putRaw("~local_player", "player"));
        QVERIFY(world.putChunkKey(bl::chunk_pos{-3, 7, 1}));
        QVERIFY(world.putChunkKey(bl::chunk_pos{6, -2, 0}, bl::chunk_key::BlockEntity));
        QVERIFY(world.close());

        bl::bedrock_level level(false, {});
        QVERIFY(level.open(world.path().toStdString()));
        DataKeyIndex index;
        const std::atomic_bool stop{false};
        std::uint64_t scanned = 0;
        std::uint64_t indexed = 0;
        QVERIFY(index.load(level, stop, [&](std::uint64_t scanned_keys, std::uint64_t indexed_keys) {
            scanned = scanned_keys;
            indexed = indexed_keys;
        }));
        QCOMPARE(scanned, std::uint64_t{4});
        QCOMPARE(indexed, std::uint64_t{4});
        QCOMPARE(index.size(), std::size_t{4});
        QCOMPARE(index.categoryCount(DataKeyCategory::Chunks), std::uint64_t{2});
        QCOMPARE(index.categoryValueSize(DataKeyCategory::MapItems), std::uint64_t{3});
        QCOMPARE(index.categoryValueSize(DataKeyCategory::Players), std::uint64_t{6});

        const auto [chunk_first, chunk_end] = index.categoryRange(DataKeyCategory::Chunks);
        const auto [nether_first, nether_end] = index.dimensionRange(DataKeyCategory::Chunks, 1);
        QCOMPARE(chunk_end - chunk_first, std::size_t{2});
        QCOMPARE(nether_first, chunk_first + 1);
        QCOMPARE(nether_end, chunk_end);
        QCOMPARE(index.entries().at(nether_first).group_x, -3);
        QCOMPARE(index.entries().at(nether_first).group_z, 7);
        QVERIFY(index.isNbtEntry(chunk_first));
        QVERIFY(!index.isNbtEntry(nether_first));
        const auto [map_first, map_end] = index.categoryRange(DataKeyCategory::MapItems);
        QCOMPARE(map_end - map_first, std::size_t{1});
        QCOMPARE(index.keyForEntry(map_first), std::string_view("map_1"));
    }

    void searchModel_query() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.putRaw("map_a", "1"));
        QVERIFY(world.putRaw("map_b", "longer"));
        QVERIFY(world.putRaw("~local_player", "unrelated"));
        QVERIFY(world.putRaw(std::string_view("\x00\xff", 2), "binary key"));
        QVERIFY(world.close());

        DataManagerSession session(world.path(), QStringLiteral("Generated"));
        auto* model = session.searchModel();
        QAbstractItemModelTester tester(model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        const auto label = [model](int row) { return model->data(model->index(row, 0), DataKeySearchModel::LabelRole).toString(); };
        session.open();
        session.searchKeys(QStringLiteral("map_"), true, false);
        QTRY_VERIFY_WITH_TIMEOUT(!session.loading() && !session.searching(), kTimeoutMs);
        QVERIFY2(session.searchError().isEmpty(), qPrintable(session.searchError()));
        QCOMPARE(session.searchResultCount(), 2);
        QVERIFY(!session.searchTruncated());
        QCOMPARE(label(0), QStringLiteral("map_a"));
        QCOMPARE(label(1), QStringLiteral("map_b"));
        session.setSearchSortBySize(true);
        QCOMPARE(label(0), QStringLiteral("map_b"));
        QCOMPARE(model->data(model->index(0, 0), DataKeySearchModel::SizeRole).toString(), QStringLiteral("6 B"));

        session.searchKeys(QStringLiteral("map_a"), false, false);
        QTRY_VERIFY_WITH_TIMEOUT(!session.searching(), kTimeoutMs);
        QCOMPARE(session.searchResultCount(), 1);
        QCOMPARE(label(0), QStringLiteral("map_a"));
        session.searchKeys(QStringLiteral("00 FF"), false, true);
        QTRY_VERIFY_WITH_TIMEOUT(!session.searching(), kTimeoutMs);
        QCOMPARE(session.searchResultCount(), 1);
        QCOMPARE(model->data(model->index(0, 0), DataKeySearchModel::SizeRole).toString(), QStringLiteral("10 B"));
        session.searchKeys(QStringLiteral("0G"), false, true);
        QVERIFY(!session.searchError().isEmpty());
        QCOMPARE(session.searchResultCount(), 0);
    }

    void treeModel_expand() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.putRaw("map_a", "1"));
        QVERIFY(world.putRaw("map_b", "longer"));
        QVERIFY(world.close());

        DataManagerSession session(world.path(), QStringLiteral("Generated"));
        auto* model = session.model();
        QAbstractItemModelTester tester(model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        const auto data = [model](int row, int role) { return model->data(model->index(row, 0), role); };
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(!session.loading(), kTimeoutMs);
        QVERIFY2(session.errorMessage().isEmpty(), qPrintable(session.errorMessage()));
        QCOMPARE(session.totalKeys(), qulonglong{2});
        QCOMPARE(session.keyCount(), 1);
        QVERIFY(data(0, DataKeyTreeModel::HasChildrenRole).toBool());
        QVERIFY(!data(0, DataKeyTreeModel::ExpandedRole).toBool());
        QVERIFY(!session.captureContext(0, false));
        QVERIFY(session.toggleKey(0));
        QCOMPARE(session.keyCount(), 3);
        QVERIFY(data(0, DataKeyTreeModel::ExpandedRole).toBool());
        QCOMPARE(data(1, DataKeyTreeModel::DepthRole).toInt(), data(0, DataKeyTreeModel::DepthRole).toInt() + 1);
        QCOMPARE(data(1, DataKeyTreeModel::KeyRole).toString(), QStringLiteral("map_a"));
        QVERIFY(data(1, DataKeyTreeModel::CopyableRole).toBool());
        QVERIFY(session.toggleKey(0));
        QCOMPARE(session.keyCount(), 1);

        session.setTreeSortBySize(true);
        QVERIFY(session.toggleKey(0));
        QCOMPARE(data(1, DataKeyTreeModel::KeyRole).toString(), QStringLiteral("map_b"));
        QCOMPARE(data(1, DataKeyTreeModel::SizeRole).toString(), QStringLiteral("6 B"));
        QCOMPARE(data(2, DataKeyTreeModel::KeyRole).toString(), QStringLiteral("map_a"));
    }

    void bulkIndexPagingAndLatestSearch() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.close());
        constexpr int key_count = 2001;
        const auto key = [](int i) { return QStringLiteral("map_%1").arg(i, 4, 10, QLatin1Char('0')); };
        {
            bl::bedrock_level level(false, {});
            QVERIFY(level.open(world.path().toStdString()));
            leveldb::WriteBatch batch;
            for (int i = 0; i < key_count; ++i) batch.Put(key(i).toStdString(), "value");
            const auto status = level.db()->Write(leveldb::WriteOptions{}, &batch);
            QVERIFY2(status.ok(), status.ToString().c_str());
        }

        DataManagerSession session(world.path(), QStringLiteral("Generated"));
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(!session.loading(), kTimeoutMs);
        QVERIFY2(session.errorMessage().isEmpty(), qPrintable(session.errorMessage()));
        QCOMPARE(session.totalKeys(), qulonglong{key_count});
        const auto* tree = session.model();
        QVERIFY(session.toggleKey(0));
        QCOMPARE(tree->rowCount(), 502);
        QVERIFY(tree->data(tree->index(501, 0), DataKeyTreeModel::LoadMoreRole).toBool());
        QVERIFY(session.toggleKey(501));
        QCOMPARE(tree->rowCount(), 1002);
        QCOMPARE(tree->data(tree->index(501, 0), DataKeyTreeModel::KeyRole).toString(), key(500));
        QVERIFY(tree->data(tree->index(1001, 0), DataKeyTreeModel::LoadMoreRole).toBool());

        session.searchKeys(QStringLiteral("map_"), true, false);
        QTRY_VERIFY_WITH_TIMEOUT(!session.searching(), kTimeoutMs);
        QVERIFY2(session.searchError().isEmpty(), qPrintable(session.searchError()));
        QCOMPARE(session.searchResultCount(), 2000);
        QVERIFY(session.searchTruncated());

        const auto* search = session.searchModel();
        QSignalSpy published(search, &QAbstractItemModel::modelReset);
        session.searchKeys(QStringLiteral("map_"), true, false);
        session.searchKeys(key(123), false, false);
        session.searchKeys(key(key_count - 1), false, false);
        QTRY_VERIFY_WITH_TIMEOUT(!session.searching(), kTimeoutMs);
        QVERIFY2(session.searchError().isEmpty(), qPrintable(session.searchError()));
        QVERIFY(!session.searchTruncated());
        QCOMPARE(session.searchResultCount(), 1);
        QCOMPARE(published.count(), 1);
        QCOMPARE(search->data(search->index(0, 0), DataKeySearchModel::LabelRole).toString(), key(key_count - 1));
    }

    void hexModel_rows() {
        const std::string bytes("\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f\xff", 17);
        DataValueHexModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        const auto data = [&model](int row, int role) { return model.data(model.index(row, 0), role).toString(); };
        model.setValue(&bytes);
        QCOMPARE(model.bytesPerRow(), 8);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(data(0, DataValueHexModel::HexRole), QStringLiteral("00 01 02 03 04 05 06 07"));
        QCOMPARE(data(2, DataValueHexModel::OffsetRole), QStringLiteral("00000010"));
        QCOMPARE(data(2, DataValueHexModel::HexRole), QStringLiteral("FF"));
        model.setBytesPerRow(16);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(data(0, DataValueHexModel::HexRole), QStringLiteral("00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F"));
        QCOMPARE(data(1, DataValueHexModel::OffsetRole), QStringLiteral("00000010"));
        QCOMPARE(data(1, DataValueHexModel::HexRole), QStringLiteral("FF"));
        model.clear();
        QCOMPARE(model.rowCount(), 0);
    }

    void exportValue() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        const QByteArray payload("\x00\xff\x12\x00", 4);
        QVERIFY(world.putRaw(std::string_view("\x00\xff", 2), payload.toStdString()));
        QVERIFY(world.close());

        DataManagerSession session(world.path(), QStringLiteral("Generated"));
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(!session.loading(), kTimeoutMs);
        QVERIFY2(session.errorMessage().isEmpty(), qPrintable(session.errorMessage()));
        session.searchKeys(QStringLiteral("00 FF"), false, true);
        QTRY_VERIFY_WITH_TIMEOUT(!session.searching(), kTimeoutMs);
        QCOMPARE(session.searchResultCount(), 1);

        session.selectSearchResult(0);
        QVERIFY(session.selectedBinaryAvailable());
        QVERIFY(!session.selectedNbtAvailable());
        QCOMPARE(session.selectedValueSize(), payload.size());
        QVERIFY(session.captureContext(0, true));
        session.clearSearch();
        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        QFile file(destination.filePath(QStringLiteral("value.bin")));
        const auto url = QUrl::fromLocalFile(file.fileName());
        QSignalSpy exported(&session, &DataManagerSession::valueExported);
        session.exportContextValue(url);
        QTRY_COMPARE_WITH_TIMEOUT(exported.count(), 1, kTimeoutMs);
        QCOMPARE(exported.first().at(0).toString(), url.toString());
        const QString error = exported.first().at(1).toString();
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(!session.exporting());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), payload);
    }
};

QTEST_MAIN(TstDataManager)
#include "tst_datamanager.moc"

// World files (P0): LevelOperator, WorldSource, RecentWorldStore, leveldb_xor.
// Test items are listed in test/README.md.

#include <QDir>
#include <QFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>
#include <algorithm>

#include "base/apppaths.h"
#include "base/config.h"
#include "bedrock_level.h"
#include "io/documentio.h"
#include "loader/leveldbxor.h"
#include "loader/leveloperator.h"
#include "loader/recentworldstore.h"
#include "loader/worldscanservice.h"
#include "loader/worldsource.h"
#include "support/testsupport.h"
#include "support/testworld.h"

class TstWorldFiles : public QObject {
    Q_OBJECT

   private slots:
    void init() { testsupport::clearAppData(); }

    void mcworld_import() {
        QTemporaryDir dir;
        QString error;
        const QString world = testsupport::extractFixtureWorld(dir, &error);
        QVERIFY2(!world.isEmpty(), qPrintable(error));
        QVERIFY(QFileInfo(QDir(world).filePath(QStringLiteral("level.dat"))).isFile());
        QVERIFY(QFileInfo(QDir(world).filePath(QStringLiteral("db"))).isDir());
        QVERIFY(LevelOperator::isCompleteWorld(world));
        // The staging directory is removed after publishing.
        QCOMPARE(QDir(dir.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden), QStringList{QStringLiteral("world")});
    }

    void mcworld_importInvalid() {
        QTemporaryDir dir;
        const QString archive = dir.filePath(QStringLiteral("broken.mcworld"));
        QFile file(archive);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("this is not a zip archive");
        file.close();

        const QString target = dir.filePath(QStringLiteral("world"));
        QVERIFY(!LevelOperator::extractToInternal(QUrl::fromLocalFile(archive), target).isEmpty());
        QVERIFY(!QFileInfo::exists(target));

        const QString missing = dir.filePath(QStringLiteral("missing.mcworld"));
        QVERIFY(!LevelOperator::extractToInternal(QUrl::fromLocalFile(missing), target).isEmpty());
        QVERIFY(!QFileInfo::exists(target));
    }

    void mcworld_importExistingTarget() {
        TestWorld source(QStringLiteral("Source world"));
        TestWorld target(QStringLiteral("Existing world"));
        QVERIFY2(source.valid(), qPrintable(source.lastError()));
        QVERIFY2(target.valid(), qPrintable(target.lastError()));
        QVERIFY(source.putRaw("import_marker", "source value"));
        QVERIFY(target.putRaw("import_marker", "existing value"));
        QVERIFY(source.close());
        QVERIFY(target.close());

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto archive = QUrl::fromLocalFile(dir.filePath(QStringLiteral("source.mcworld")));
        const auto export_error = LevelOperator::exportMcworld(source.path(), archive);
        QVERIFY2(export_error.isEmpty(), qPrintable(export_error));
        QVERIFY(LevelOperator::isCompleteWorld(target.path()));
        QVERIFY(!LevelOperator::extractToInternal(archive, target.path()).isEmpty());

        const auto metadata = readWorldMetadata(target.path());
        QVERIFY(metadata.isValid);
        QCOMPARE(metadata.levelName, std::string("Existing world"));
        bl::bedrock_level reopened(false, {});
        QVERIFY(reopened.open(target.path().toStdString()));
        std::string value;
        QVERIFY(reopened.load_raw("import_marker", value));
        QCOMPARE(value, std::string("existing value"));
    }

    void isCompleteWorld() {
        QTemporaryDir dir;
        const QString world = testsupport::extractFixtureWorld(dir);
        QVERIFY(LevelOperator::isCompleteWorld(world));

        QVERIFY(!LevelOperator::isCompleteWorld(dir.filePath(QStringLiteral("missing"))));
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("empty")));
        QVERIFY(!LevelOperator::isCompleteWorld(dir.filePath(QStringLiteral("empty"))));

        // A world without a parseable level.dat is incomplete.
        QFile level_dat(QDir(world).filePath(QStringLiteral("level.dat")));
        QVERIFY(level_dat.open(QIODevice::WriteOnly | QIODevice::Truncate));
        level_dat.write("broken");
        level_dat.close();
        QVERIFY(!LevelOperator::isCompleteWorld(world));
    }

    void generatedWorld_isComplete() {
        TestWorld world(QStringLiteral("Generated"));
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.close());
        QVERIFY(LevelOperator::isCompleteWorld(world.path()));

        const WorldMetadata metadata = readWorldMetadata(world.path());
        QVERIFY(metadata.isValid);
        QCOMPARE(metadata.levelName, std::string("Generated"));
        QVERIFY(QFileInfo(QDir(world.path()).filePath(QStringLiteral("db"))).isDir());
    }

    void worldSource_metadata() {
        QTemporaryDir dir;
        const QString world = testsupport::extractFixtureWorld(dir);
        const WorldMetadata metadata = readWorldMetadata(world);
        QVERIFY(metadata.isValid);
        QCOMPARE(QString::fromStdString(metadata.path), io::DocumentIo::canonicalLocalPath(world));
        QVERIFY(!metadata.levelName.empty());
        QVERIFY(metadata.lastModified > 0);
        QVERIFY(!metadata.xorEncrypted);

        QVERIFY(!readWorldMetadata(dir.filePath(QStringLiteral("missing"))).isValid);
        QVERIFY(!readWorldMetadata(QString()).isValid);
    }

    void worldSource_scan() {
        QTemporaryDir dir;
        QVERIFY(!testsupport::extractFixtureWorld(dir, nullptr, QStringLiteral("first")).isEmpty());
        QVERIFY(!testsupport::extractFixtureWorld(dir, nullptr, QStringLiteral("second")).isEmpty());
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("not-a-world")));
        QFile loose(dir.filePath(QStringLiteral("loose.txt")));
        QVERIFY(loose.open(QIODevice::WriteOnly));
        loose.close();

        const auto worlds = scanWorldSource(WorldSource{dir.path(), WorldSourceKind::Other});
        QCOMPARE(worlds.size(), std::size_t{2});
        for (const auto& world : worlds) {
            QVERIFY(world.isValid);
            QCOMPARE(world.sourceKind, WorldSourceKind::Other);
        }

        QVERIFY(scanWorldSource(WorldSource{dir.filePath(QStringLiteral("missing")), WorldSourceKind::Other}).empty());
        QVERIFY(scanWorldSource(WorldSource{}).empty());
    }

    void mcworld_export() {
        QTemporaryDir dir;
        TestWorld world(QStringLiteral("Generated terrain"));
        QVERIFY2(world.generateDefaultChunks() && world.close(), qPrintable(world.lastError()));
        const QString archive = dir.filePath(QStringLiteral("export.mcworld"));
        const QString error = LevelOperator::exportMcworld(world.path(), QUrl::fromLocalFile(archive));
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(QFileInfo(archive).size() > 0);

        const QString reimported = dir.filePath(QStringLiteral("reimported"));
        const QString import_error = LevelOperator::extractToInternal(QUrl::fromLocalFile(archive), reimported);
        QVERIFY2(import_error.isEmpty(), qPrintable(import_error));
        QCOMPARE(readWorldMetadata(reimported).levelName, std::string("Generated terrain"));
        bl::bedrock_level reopened(false, {});
        QVERIFY(reopened.open(reimported.toStdString()));
        const bl::chunk_pos overworld{-1, -1, 0};
        for (const auto& position : {overworld, bl::chunk_pos{-2, 1, 1}, bl::chunk_pos{1, -2, 2}}) {
            bl::raw_chunk chunk(position);
            QVERIFY(chunk.read(reopened));
            const auto expected = makeProceduralChunk(position);
            QCOMPARE(chunk.get_y_range(), expected.get_y_range());
            for (const auto& [y, payload] : expected.get_sub_chunks()) {
                QCOMPARE(chunk.get_sub_chunk(y), std::string_view(payload));
            }
        }
    }

    void internalWorld_delete() {
        QString fixture_error;
        const QString archive = testsupport::fixtureWorldArchive(&fixture_error);
        QVERIFY2(!archive.isEmpty(), qPrintable(fixture_error));
        const QString target = LevelOperator::targetForSource(archive, QStringLiteral("Generated fixture"));
        QVERIFY(!target.isEmpty());
        QVERIFY(target.startsWith(app_paths::dataDirectory()));
        const QString error = LevelOperator::extractToInternal(QUrl::fromLocalFile(archive), target);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(LevelOperator::isInternalWorld(target));

        QVERIFY(LevelOperator::deleteInternalWorld(target).isEmpty());
        QVERIFY(!QFileInfo::exists(target));
    }

    void internalWorld_rejectsExternal() {
        QTemporaryDir dir;
        const QString world = testsupport::extractFixtureWorld(dir);
        QVERIFY(!LevelOperator::isInternalWorld(world));
        QVERIFY(!LevelOperator::deleteInternalWorld(world).isEmpty());
        QVERIFY(LevelOperator::isCompleteWorld(world));
    }

    void recentWorldStore_addDedup() {
        QTemporaryDir dir;
        RecentWorldStore store;
        QVERIFY(store.paths().isEmpty());
        const QString first = dir.filePath(QStringLiteral("a"));
        const QString second = dir.filePath(QStringLiteral("b"));
        QVERIFY(QDir().mkpath(first));
        QVERIFY(QDir().mkpath(second));

        store.add(first);
        store.add(second);
        store.add(first);
        QCOMPARE(store.paths().size(), 2);
        // Most recent first.
        QCOMPARE(store.paths().at(0), io::DocumentIo::canonicalLocalPath(first));
        QCOMPARE(store.paths().at(1), io::DocumentIo::canonicalLocalPath(second));

        store.add(QString());
        QCOMPARE(store.paths().size(), 2);
    }

    void recentWorldStore_limit() {
        QTemporaryDir dir;
        RecentWorldStore store;
        for (int i = 0; i < RecentWorldStore::MaxHistory + 3; ++i) {
            const QString path = dir.filePath(QStringLiteral("world%1").arg(i));
            QVERIFY(QDir().mkpath(path));
            store.add(path);
        }
        QCOMPARE(store.paths().size(), RecentWorldStore::MaxHistory);
        QCOMPARE(store.paths().first(),
                 io::DocumentIo::canonicalLocalPath(dir.filePath(QStringLiteral("world%1").arg(RecentWorldStore::MaxHistory + 2))));
    }

    void recentWorldStore_persist() {
        QTemporaryDir dir;
        const QString world = dir.filePath(QStringLiteral("world"));
        QVERIFY(QDir().mkpath(world));
        {
            RecentWorldStore store;
            store.add(world);
            store.save();
        }
        RecentWorldStore reloaded;
        QCOMPARE(reloaded.paths(), QStringList{io::DocumentIo::canonicalLocalPath(world)});
    }

    void recentWorldStore_pruneMissing() {
        QTemporaryDir dir;
        const QString kept = dir.filePath(QStringLiteral("kept"));
        const QString removed = dir.filePath(QStringLiteral("removed"));
        QVERIFY(QDir().mkpath(kept));
        QVERIFY(QDir().mkpath(removed));
        RecentWorldStore store;
        store.add(kept);
        store.add(removed);
        QVERIFY(QDir(removed).removeRecursively());

        QCOMPARE(store.pruneMissing(), 1);
        QCOMPARE(store.paths(), QStringList{io::DocumentIo::canonicalLocalPath(kept)});
        // Pruning persists the change.
        QCOMPARE(RecentWorldStore().paths(), store.paths());
    }

    void leveldbXor_plainWorld() {
        QTemporaryDir dir;
        const QString world = testsupport::extractFixtureWorld(dir);
        QVERIFY(!leveldb_xor::isEncrypted(world));
        QVERIFY(!leveldb_xor::isEncrypted(dir.filePath(QStringLiteral("missing"))));
    }
    void worldScan_service() {
        TestWorld fixture(QStringLiteral("Scan fixture"));
        QVERIFY2(fixture.valid(), qPrintable(fixture.lastError()));
        QVERIFY(fixture.close());
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString first_source = directory.filePath(QStringLiteral("first"));
        const QString second_source = directory.filePath(QStringLiteral("second"));
        const QString first_world = QDir(first_source).filePath(QStringLiteral("world"));
        const QString second_world = QDir(second_source).filePath(QStringLiteral("world"));
        for (const QString& path : {first_world, second_world}) {
            QVERIFY(QDir().mkpath(path));
            const auto error = LevelOperator::exportFolder(fixture.path(), QUrl::fromLocalFile(path));
            QVERIFY2(error.isEmpty(), qPrintable(error));
        }
        const QString missing = QDir(first_source).filePath(QStringLiteral("missing"));
        const QString first_path = io::DocumentIo::canonicalLocalPath(first_world);
        const QString second_path = io::DocumentIo::canonicalLocalPath(second_world);
        const QStringList previous_paths = setting::current().customWorldPaths;
        const auto restore_paths = qScopeGuard([&] { (void)setting::saveCustomWorldPaths(previous_paths); });
        const auto error = setting::saveCustomWorldPaths({first_source, second_source, first_source + QStringLiteral("/.")});
        QVERIFY2(error.isEmpty(), qPrintable(error));

        WorldScanService scan;
        QSignalSpy finished(&scan, &WorldScanService::finished);
        const auto fixtureCount = [&](const std::vector<WorldMetadata>& worlds) {
            return std::ranges::count_if(worlds, [&](const WorldMetadata& world) {
                const auto path = QString::fromStdString(world.path);
                return path == first_path || path == second_path;
            });
        };
        QList<int> partial_counts;
        connect(&scan, &WorldScanService::partialWorldsChanged, &scan, [&] {
            const int count = fixtureCount(scan.worlds());
            if (count > 0 && (partial_counts.isEmpty() || count != partial_counts.last())) partial_counts.append(count);
        });
        QVERIFY(scan.start({second_world, first_world, first_world + QStringLiteral("/."), missing}, true, true));
        QVERIFY(scan.isLoading());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 15000);
        QVERIFY(!scan.isLoading());
        QVERIFY2(scan.error().isEmpty(), qPrintable(scan.error()));
        QCOMPARE(finished.first().first().toBool(), true);
        QCOMPARE(partial_counts, (QList<int>{1, 2}));
        QCOMPARE(fixtureCount(scan.worlds()), 2);
        QCOMPARE(scan.recentWorlds().size(), std::size_t{2});
        QCOMPARE(QString::fromStdString(scan.recentWorlds().at(0).path), second_path);
        QCOMPARE(QString::fromStdString(scan.recentWorlds().at(1).path), first_path);
    }

    void worldScan_keepsLatestQueuedRequest() {
        TestWorld first(QStringLiteral("First"));
        TestWorld latest(QStringLiteral("Latest"));
        QVERIFY2(first.valid(), qPrintable(first.lastError()));
        QVERIFY2(latest.valid(), qPrintable(latest.lastError()));
        QVERIFY(first.close());
        QVERIFY(latest.close());

        WorldScanService scan;
        QSignalSpy finished(&scan, &WorldScanService::finished);
        QStringList finished_names;
        connect(&scan, &WorldScanService::finished, &scan, [&] {
            for (const auto& world : scan.recentWorlds()) finished_names.append(QString::fromStdString(world.levelName));
        });
        QVERIFY(scan.start({first.path()}, false));
        QVERIFY(!scan.start({}, true, true));
        QVERIFY(!scan.start({latest.path()}, false));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 15000);
        QVERIFY(!scan.isLoading());
        QVERIFY2(scan.error().isEmpty(), qPrintable(scan.error()));
        QCOMPARE(finished_names, (QStringList{QStringLiteral("First"), QStringLiteral("Latest")}));
        QVERIFY(!finished.at(0).first().toBool());
        QVERIFY(!finished.at(1).first().toBool());
        QVERIFY(scan.worlds().empty());
        QVERIFY(scan.sources().empty());
        QCOMPARE(scan.recentWorlds().size(), std::size_t{1});
        QCOMPARE(QString::fromStdString(scan.recentWorlds().front().path), io::DocumentIo::canonicalLocalPath(latest.path()));
    }

    void exportFolder() {
        TestWorld world(QStringLiteral("Folder export"));
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.putRaw("export_marker", "source database value"));
        QVERIFY(world.close());

        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        QFile level_dat(destination.filePath(QStringLiteral("level.dat")));
        const QByteArray stale_metadata("stale metadata");
        QVERIFY(level_dat.open(QIODevice::WriteOnly));
        QCOMPARE(level_dat.write(stale_metadata), stale_metadata.size());
        level_dat.close();

        QFile unrelated(destination.filePath(QStringLiteral("notes.txt")));
        const QByteArray notes("keep this file");
        QVERIFY(unrelated.open(QIODevice::WriteOnly));
        QCOMPARE(unrelated.write(notes), notes.size());
        unrelated.close();

        const QString error = LevelOperator::exportFolder(world.path(), QUrl::fromLocalFile(destination.path()));
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(LevelOperator::isCompleteWorld(destination.path()));
        QCOMPARE(readWorldMetadata(destination.path()).levelName, std::string("Folder export"));
        QVERIFY(unrelated.open(QIODevice::ReadOnly));
        QCOMPARE(unrelated.readAll(), notes);

        bl::bedrock_level exported(false, {});
        QVERIFY(exported.open(destination.path().toStdString()));
        std::string value;
        QVERIFY(exported.load_raw("export_marker", value));
        QCOMPARE(value, std::string("source database value"));
    }
};

QTEST_MAIN(TstWorldFiles)
#include "tst_worldfiles.moc"

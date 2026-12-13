// Chunk editing, batch persistence and cross-world clipboard placement.

#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QtTest>
#include <algorithm>
#include <array>
#include <optional>

#include "base/appcontext.h"
#include "base/binaryclipboard.h"
#include "chunk_data_position.h"
#include "controller/chunkeditorcontroller.h"
#include "controller/nbtdocumentcontroller.h"
#include "controller/worldsession.h"
#include "loader/asynclevelloader.h"
#include "nbt.h"
#include "support/testsupport.h"
#include "support/testworld.h"

namespace {
    constexpr int kOpenTimeoutMs = 60000;

    std::vector<bl::chunk_pos> indexedChunks(AsyncLevelLoader* loader) {
        std::vector<bl::chunk_pos> result;
        if (!loader) return result;
        for (const auto& [dimension, count] : loader->chunkCoords().dimensionCounts()) {
            if (count == 0) continue;
            auto chunks = loader->chunkCoords().chunksInDimension(dimension);
            result.insert(result.end(), chunks.begin(), chunks.end());
        }
        return result;
    }

    int findHsa(const QVariantList& areas, const QVariantMap& expected) {
        for (int index = 0; index < areas.size(); ++index) {
            const QVariantMap candidate = areas.at(index).toMap();
            bool matches = true;
            for (const auto key : {QStringLiteral("type"), QStringLiteral("minX"), QStringLiteral("minY"), QStringLiteral("minZ"),
                                   QStringLiteral("maxX"), QStringLiteral("maxY"), QStringLiteral("maxZ")}) {
                if (candidate.value(key) != expected.value(key)) {
                    matches = false;
                    break;
                }
            }
            if (matches) return index;
        }
        return -1;
    }
}  // namespace

class TstChunkEdit : public QObject {
    Q_OBJECT

   private slots:
    void initTestCase() { context_ = std::make_unique<AppContext>(); }
    void cleanupTestCase() { context_.reset(); }

    void openChunk_snapshot() {
        QTemporaryDir directory;
        TestWorld fixture;
        QVERIFY2(fixture.generateDefaultChunks() && fixture.close(), qPrintable(fixture.lastError()));
        const QString world = fixture.path();
        WorldSession session(world, QStringLiteral("Fixture"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));

        const auto chunks = indexedChunks(session.loader());
        QVERIFY(!chunks.empty());
        const auto position = chunks.front();
        auto* editor = session.chunkEditor();
        editor->openChunk(position.x, position.z, position.dim);
        QTRY_VERIFY_WITH_TIMEOUT(!editor->loading(), kOpenTimeoutMs);
        QVERIFY2(editor->hasChunk(), qPrintable(editor->errorMessage()));
        QCOMPARE(editor->chunkX(), position.x);
        QCOMPARE(editor->chunkZ(), position.z);
        QCOMPARE(editor->dimension(), position.dim);
        QVERIFY(!editor->yRange().isEmpty());

        const QVariantList statistics = editor->statistics();
        QVERIFY(!statistics.isEmpty());
        const QUrl exportPath = QUrl::fromLocalFile(directory.filePath(QStringLiteral("statistic.bin")));
        QVERIFY(editor->exportStatistic(0, exportPath));
        QFile exported(exportPath.toLocalFile());
        QVERIFY(exported.open(QIODevice::ReadOnly));
        QCOMPARE(exported.size(), statistics.front().toMap().value(QStringLiteral("size")).toLongLong());
        session.close();
    }

    void openChunk_absent() {
        TestWorld fixture;
        QVERIFY2(fixture.generateDefaultChunks() && fixture.close(), qPrintable(fixture.lastError()));
        const QString world = fixture.path();
        WorldSession session(world, QStringLiteral("Fixture"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));

        const bl::chunk_pos absent(100000, 100000, 0);
        QVERIFY(!session.loader()->chunkCoords().contains(absent));
        auto* editor = session.chunkEditor();
        editor->openChunk(absent.x, absent.z, absent.dim);
        QTRY_VERIFY_WITH_TIMEOUT(!editor->loading(), kOpenTimeoutMs);
        QVERIFY(!editor->hasChunk());
        QVERIFY(!editor->errorMessage().isEmpty());
        session.close();
    }

    void hsa_addEditRemove() {
        TestWorld fixture;
        QVERIFY2(fixture.generateDefaultChunks() && fixture.close(), qPrintable(fixture.lastError()));
        const QString world = fixture.path();
        WorldSession session(world, QStringLiteral("Fixture"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY(!session.failed());
        const auto chunks = indexedChunks(session.loader());
        QVERIFY(!chunks.empty());
        const auto position = chunks.front();

        auto* editor = session.chunkEditor();
        editor->openChunk(position.x, position.z, position.dim);
        QTRY_VERIFY_WITH_TIMEOUT(!editor->loading() && editor->hasChunk(), kOpenTimeoutMs);
        const int before = editor->hsaAreas().size();

        const int index = editor->addHsa(bl::SwampHut, 0, 0, 0, 15, 15, 15);
        QVERIFY(index >= 0);
        QVERIFY(editor->dirty());
        QCOMPARE(editor->hsaAreas().size(), before + 1);
        QVERIFY(editor->setHsaBounds(index, 1, 2, 3, 10, 11, 12));
        QVERIFY(editor->setHsaType(index, bl::OceanMonument));

        const QVariantMap area = editor->hsaAreas().at(index).toMap();
        QCOMPARE(area.value(QStringLiteral("type")).toInt(), static_cast<int>(bl::OceanMonument));
        QCOMPARE(area.value(QStringLiteral("minX")).toInt(), 1);
        QCOMPARE(area.value(QStringLiteral("maxZ")).toInt(), 12);

        QVERIFY(editor->removeHsa(index));
        QCOMPARE(editor->hsaAreas().size(), before);
        QVERIFY(editor->dirty());
        session.close();
    }

    void saveToCache_persists() {
        TestWorld fixture;
        QVERIFY2(fixture.generateDefaultChunks() && fixture.close(), qPrintable(fixture.lastError()));
        const QString world = fixture.path();
        bl::chunk_pos position;
        int baseline = 0;
        {
            WorldSession session(world, QStringLiteral("Fixture"), *context_);
            session.open();
            QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
            QVERIFY(!session.failed());
            const auto chunks = indexedChunks(session.loader());
            QVERIFY(!chunks.empty());
            position = chunks.front();

            auto* editor = session.chunkEditor();
            editor->openChunk(position.x, position.z, position.dim);
            QTRY_VERIFY_WITH_TIMEOUT(!editor->loading() && editor->hasChunk(), kOpenTimeoutMs);
            baseline = editor->hsaAreas().size();
            const int new_area = editor->addHsa(bl::SwampHut, 2, 3, 4, 8, 9, 10);
            QVERIFY(new_area >= 0);
            const QVariantMap expected = editor->hsaAreas().at(new_area).toMap();
            QVERIFY(editor->dirty());
            QVERIFY(editor->saveToCache());
            QVERIFY(!editor->dirty());
            QVERIFY(session.loader()->isDirty());

            QSignalSpy saved(&session, &WorldSession::saved);
            QSignalSpy saveFailed(&session, &WorldSession::saveFailed);
            QVERIFY(session.commit());
            QTRY_VERIFY_WITH_TIMEOUT(saved.count() > 0 || saveFailed.count() > 0, kOpenTimeoutMs);
            QVERIFY2(saved.count() == 1, qPrintable(saveFailed.isEmpty() ? QString{} : saveFailed.first().first().toString()));
            QVERIFY(findHsa(editor->hsaAreas(), expected) >= 0);
            session.close();
        }

        WorldSession reopened(world, QStringLiteral("Fixture"), *context_);
        reopened.open();
        QTRY_VERIFY_WITH_TIMEOUT(reopened.ready() || reopened.failed(), kOpenTimeoutMs);
        QVERIFY(!reopened.failed());
        auto* editor = reopened.chunkEditor();
        editor->openChunk(position.x, position.z, position.dim);
        QTRY_VERIFY_WITH_TIMEOUT(!editor->loading() && editor->hasChunk(), kOpenTimeoutMs);
        QCOMPARE(editor->hsaAreas().size(), baseline + 1);
        const QVariantMap expected = QVariantMap{
            {QStringLiteral("type"), static_cast<int>(bl::SwampHut)},
            {QStringLiteral("minX"), 2},
            {QStringLiteral("minY"), 3},
            {QStringLiteral("minZ"), 4},
            {QStringLiteral("maxX"), 8},
            {QStringLiteral("maxY"), 9},
            {QStringLiteral("maxZ"), 10},
        };
        QVERIFY(findHsa(editor->hsaAreas(), expected) >= 0);
        reopened.close();
    }

    void chunkStorage_commitBatch() {
        TestWorld fixture;
        QVERIFY2(fixture.generateDefaultChunks() && fixture.close(), qPrintable(fixture.lastError()));
        const QString world = fixture.path();
        bl::chunk_pos modified;
        bl::chunk_pos deleted;
        int baseline = 0;
        {
            WorldSession session(world, QStringLiteral("Fixture"), *context_);
            session.open();
            QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
            QVERIFY(!session.failed());
            const auto chunks = indexedChunks(session.loader());
            QVERIFY(chunks.size() >= 2);
            modified = chunks[0];
            deleted = chunks[1];

            auto* editor = session.chunkEditor();
            editor->openChunk(modified.x, modified.z, modified.dim);
            QTRY_VERIFY_WITH_TIMEOUT(!editor->loading() && editor->hasChunk(), kOpenTimeoutMs);
            baseline = editor->hsaAreas().size();
            QVERIFY(editor->addHsa(bl::PillagerOutpost, 4, 5, 6, 12, 13, 14) >= 0);
            QVERIFY(editor->saveToCache());

            const std::array deletions{deleted};
            QVERIFY(session.loader()->deleteChunks(deletions));
            const auto [deletedCount, modifiedCount] = session.loader()->chunkModifyCounts();
            QVERIFY(deletedCount >= 1);
            QVERIFY(modifiedCount >= 1);

            QSignalSpy saved(&session, &WorldSession::saved);
            QVERIFY(session.commit());
            QTRY_VERIFY_WITH_TIMEOUT(saved.count() == 1, kOpenTimeoutMs);
            session.close();
        }

        WorldSession reopened(world, QStringLiteral("Fixture"), *context_);
        reopened.open();
        QTRY_VERIFY_WITH_TIMEOUT(reopened.ready() || reopened.failed(), kOpenTimeoutMs);
        QVERIFY(!reopened.failed());
        QVERIFY(!reopened.loader()->chunkCoords().contains(deleted));

        auto* editor = reopened.chunkEditor();
        editor->openChunk(modified.x, modified.z, modified.dim);
        QTRY_VERIFY_WITH_TIMEOUT(!editor->loading() && editor->hasChunk(), kOpenTimeoutMs);
        QCOMPARE(editor->hsaAreas().size(), baseline + 1);
        reopened.close();
    }

    void transferRegionAcrossWorlds_data() {
        QTest::addColumn<bool>("from_file");
        QTest::newRow("clipboard") << false;
        QTest::newRow("bchks file") << true;
    }

    void transferRegionAcrossWorlds() {
        QFETCH(bool, from_file);
        const bl::chunk_pos first{-5, 3, 0};
        const bl::chunk_pos last{-3, 3, 0};
        const bl::chunk_pos anchor{8, -7, 0};
        const bl::chunk_pos gap{9, -7, 0};
        const bl::chunk_pos destination_last{10, -7, 0};
        auto first_chunk = makeProceduralChunk(first);
        const auto last_chunk = makeProceduralChunk(last);
        const auto gap_chunk = makeProceduralChunk(gap);
        const bl::block_pos block_entity_pos{first.x * 16 + 2, -4, first.z * 16 + 3};
        bl::nbt::compound_tag block_entity("");
        block_entity.put(new bl::nbt::string_tag("id", "Chest"));
        bl::set_block_entity_pos(&block_entity, block_entity_pos);
        first_chunk.set_normal(bl::chunk_key::BlockEntity, block_entity.serialize());

        TestWorld source_world;
        TestWorld destination_world;
        QVERIFY2(source_world.valid(), qPrintable(source_world.lastError()));
        QVERIFY2(destination_world.valid(), qPrintable(destination_world.lastError()));
        QVERIFY(source_world.putChunk(first_chunk));
        QVERIFY(source_world.putChunk(last_chunk));
        QVERIFY(destination_world.putChunk(gap_chunk));
        QVERIFY(source_world.close());
        QVERIFY(destination_world.close());
        QTemporaryDir transfer_files;
        QVERIFY(transfer_files.isValid());
        const QString transfer_base = transfer_files.filePath(QStringLiteral("region"));
        const QUrl transfer_file = QUrl::fromLocalFile(transfer_base + QStringLiteral(".bchks"));

        WorldSession source(source_world.path(), QStringLiteral("Source"), *context_);
        source.open();
        QTRY_VERIFY_WITH_TIMEOUT(source.ready() || source.failed(), kOpenTimeoutMs);
        QVERIFY2(!source.failed(), qPrintable(source.errorMessage()));
        auto* source_map = source.mapController();
        const QSize viewport(800, 600);
        source_map->setViewportSize(viewport);
        const auto camera = source_map->cameraState();
        const auto view_center = QPointF(viewport.width() / 2.0, viewport.height() / 2.0);
        const auto chunkCenterOnScreen = [&](const bl::chunk_pos& pos) {
            return view_center + (QPointF(pos.x + 0.5, pos.z + 0.5) - camera.center) * camera.pixelsPerChunk;
        };
        source_map->beginSelectionDragAt(chunkCenterOnScreen(first));
        source_map->updateSelectionDragAt(chunkCenterOnScreen(last));
        source_map->finishSelectionDrag();
        QCOMPARE(source_map->selectionChunkCount(), 3);
        QSignalSpy transferred(source_map, &MapController::operationFinished);
        QSignalSpy transfer_failed(source_map, &MapController::operationFailed);
        if (from_file) {
            QVERIFY(source_map->exportSelectionAsync(QUrl::fromLocalFile(transfer_base)));
        } else {
            QVERIFY(source_map->copySelectionAsync());
        }
        QTRY_VERIFY_WITH_TIMEOUT(!transferred.isEmpty() || !transfer_failed.isEmpty(), kOpenTimeoutMs);
        QVERIFY2(transfer_failed.isEmpty(), qPrintable(transfer_failed.isEmpty() ? QString{} : transfer_failed.first().first().toString()));
        QCOMPARE(transferred.count(), 1);
        if (from_file) QVERIFY(QFileInfo(transfer_file.toLocalFile()).size() > 0);
        QVERIFY(!source.isDirty());
        source.close();

        WorldSession destination(destination_world.path(), QStringLiteral("Destination"), *context_);
        destination.open();
        QTRY_VERIFY_WITH_TIMEOUT(destination.ready() || destination.failed(), kOpenTimeoutMs);
        QVERIFY2(!destination.failed(), qPrintable(destination.errorMessage()));
        auto* destination_map = destination.mapController();
        auto* placement = destination_map->regionImport();
        const auto beginPlacement = [&] {
            return from_file ? destination_map->beginImportAsync(transfer_file, anchor.x, anchor.z)
                             : destination_map->beginPasteAsync(anchor.x, anchor.z);
        };
        QVERIFY(beginPlacement());
        QTRY_VERIFY_WITH_TIMEOUT(!placement->loading(), kOpenTimeoutMs);
        QVERIFY(placement->active());
        QCOMPARE(placement->chunkCount(), 2);
        QCOMPARE(placement->region(), QRegion(anchor.x, anchor.z, 1, 1) + QRegion(destination_last.x, destination_last.z, 1, 1));
        destination_map->cancelImport();
        QVERIFY(!placement->active());
        QVERIFY(!destination_map->confirmImport());
        QVERIFY(!destination.isDirty());
        QVERIFY(!destination.loader()->getRawChunk(anchor).has_value());

        QVERIFY(beginPlacement());
        QTRY_VERIFY_WITH_TIMEOUT(!placement->loading(), kOpenTimeoutMs);
        QVERIFY(placement->active());
        QSignalSpy pasted(destination_map, &MapController::operationFinished);
        QSignalSpy paste_failed(destination_map, &MapController::operationFailed);
        QVERIFY(destination_map->confirmImport());
        QTRY_VERIFY_WITH_TIMEOUT(!pasted.isEmpty() || !paste_failed.isEmpty(), kOpenTimeoutMs);
        QCOMPARE(pasted.count(), 1);
        QVERIFY(!placement->active());
        QTRY_VERIFY_WITH_TIMEOUT(destination.isDirty(), kOpenTimeoutMs);

        QSignalSpy saved(&destination, &WorldSession::saved);
        QSignalSpy save_failed(&destination, &WorldSession::saveFailed);
        QVERIFY(destination.commit());
        QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty() || !save_failed.isEmpty(), kOpenTimeoutMs);
        QCOMPARE(saved.count(), 1);
        destination.close();

        WorldSession reopened(destination_world.path(), QStringLiteral("Destination"), *context_);
        reopened.open();
        QTRY_VERIFY_WITH_TIMEOUT(reopened.ready() || reopened.failed(), kOpenTimeoutMs);
        QVERIFY2(!reopened.failed(), qPrintable(reopened.errorMessage()));
        const auto pasted_first = reopened.loader()->getRawChunk(anchor);
        const auto pasted_last = reopened.loader()->getRawChunk(destination_last);
        const auto kept_gap = reopened.loader()->getRawChunk(gap);
        QVERIFY(pasted_first.has_value());
        QVERIFY(pasted_last.has_value());
        QVERIFY(kept_gap.has_value());
        const auto matchesTerrain = [](const bl::raw_chunk& actual, const bl::raw_chunk& expected) {
            return actual.get_y_range() == expected.get_y_range() &&
                   std::ranges::all_of(expected.get_sub_chunks(), [&](const auto& entry) {
                       return actual.get_sub_chunk(entry.first) == entry.second;
                   });
        };
        QVERIFY(matchesTerrain(*pasted_first, first_chunk));
        QVERIFY(matchesTerrain(*pasted_last, last_chunk));
        QVERIFY(matchesTerrain(*kept_gap, gap_chunk));
        QVERIFY(!reopened.loader()->getRawChunk(first).has_value());
        const auto nbt = parseNbtRoots(pasted_first->get_normal_key(bl::chunk_key::BlockEntity));
        QVERIFY2(nbt.ok(), qPrintable(nbt.error));
        QCOMPARE(nbt.roots.size(), std::size_t{1});
        bl::block_pos relocated;
        QVERIFY(bl::read_block_entity_pos(nbt.roots.front().get(), relocated));
        QCOMPARE(relocated, bl::block_pos(anchor.x * 16 + 2, block_entity_pos.y, anchor.z * 16 + 3));
    }

    void rejectsCorruptRegion_data() {
        QTest::addColumn<bool>("from_file");
        QTest::newRow("clipboard") << false;
        QTest::newRow("bchks file") << true;
    }

    void rejectsCorruptRegion() {
        QFETCH(bool, from_file);
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.close());
        WorldSession session(world.path(), QStringLiteral("Destination"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));

        auto* map = session.mapController();
        auto* placement = map->regionImport();
        QSignalSpy failed(placement, &RegionImportController::failed);
        const QByteArray corrupt_payload("invalid region payload");
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        if (from_file) {
            QFile file(directory.filePath(QStringLiteral("corrupt.bchks")));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(corrupt_payload), corrupt_payload.size());
            file.close();
            QVERIFY(map->beginImportAsync(QUrl::fromLocalFile(file.fileName()), -4, 7));
        } else {
            QVERIFY(context_->binaryClipboard().write(BinaryClipboard::PayloadKind::ChunkRegion, corrupt_payload));
            QVERIFY(map->beginPasteAsync(-4, 7));
        }
        QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, kOpenTimeoutMs);
        QVERIFY(!failed.first().first().toString().isEmpty());
        QVERIFY(!placement->active());
        QVERIFY(!map->confirmImport());
        QVERIFY(!session.isDirty());
        QVERIFY(!session.loader()->getRawChunk(bl::chunk_pos{-4, 7, 0}).has_value());
    }

   private:
    std::unique_ptr<AppContext> context_;
};

QTEST_MAIN(TstChunkEdit)
#include "tst_chunkedit.moc"

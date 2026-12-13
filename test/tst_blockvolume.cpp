// Chunk and block-volume mutations against a real fixture world.

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <span>
#include <vector>

#include "base/appcontext.h"
#include "base/binaryclipboard.h"
#include "chunk_data_position.h"
#include "controller/blockvolumecontroller.h"
#include "controller/mcstructurevolumesource.h"
#include "controller/worldsession.h"
#include "loader/asynclevelloader.h"
#include "loader/blockvolumeoperator.h"
#include "loader/chunkoperator.h"
#include "mcstructure.h"
#include "support/testsupport.h"
#include "support/testworld.h"

namespace {
    constexpr int kTimeoutMs = 120000;

    bool waitUntil(const std::function<bool()>& predicate) {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < kTimeoutMs) {
            if (predicate()) return true;
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QTest::qWait(10);
        }
        return predicate();
    }

    std::vector<bl::chunk_pos> indexedChunks(AsyncLevelLoader* loader, int dimension = std::numeric_limits<int>::min()) {
        std::vector<bl::chunk_pos> result;
        if (!loader) return result;
        for (const auto& [dim, count] : loader->chunkCoords().dimensionCounts()) {
            if (count == 0 || (dimension != std::numeric_limits<int>::min() && dim != dimension)) continue;
            auto chunks = loader->chunkCoords().chunksInDimension(dim);
            result.insert(result.end(), chunks.begin(), chunks.end());
        }
        return result;
    }

    std::unique_ptr<WorldSession> openFixtureWorld(const QString& path, AppContext& context) {
        auto session = std::make_unique<WorldSession>(path, QStringLiteral("Fixture"), context);
        session->open();
        if (!waitUntil([&] { return session->ready() || session->failed(); })) return nullptr;
        return session->failed() ? nullptr : std::move(session);
    }

    QByteArray readStructure(const QString& name) {
        QFile file(testsupport::levelDataPath(QStringLiteral("mcstructures/") + name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

    bool loadArea(WorldSession& session, const bl::chunk_pos& chunk) {
        auto* volume = session.voxelView();
        volume->openArea(chunk.x, chunk.z, chunk.x, chunk.z, chunk.dim);
        return waitUntil([&] { return !volume->busy(); }) && volume->hasVoxelModel();
    }

    bool prepareProceduralWorld(TestWorld& world) { return world.generateDefaultChunks() && world.close(); }

    bool commitSession(WorldSession& session, QString* error = nullptr) {
        QSignalSpy saved(&session, &WorldSession::saved);
        QSignalSpy failed(&session, &WorldSession::saveFailed);
        if (!session.commit()) {
            if (error) *error = QStringLiteral("commit() rejected the save");
            return false;
        }
        if (!waitUntil([&] { return saved.count() > 0 || failed.count() > 0; })) {
            if (error) *error = QStringLiteral("save timed out");
            return false;
        }
        if (!failed.isEmpty() && error) *error = failed.first().first().toString();
        return saved.count() == 1 && failed.isEmpty();
    }
}  // namespace

class TstBlockVolume : public QObject {
    Q_OBJECT

   private slots:
    void initTestCase() { context_ = std::make_unique<AppContext>(); }
    void cleanupTestCase() { context_.reset(); }

    void deleteArea() {
        TestWorld world;
        QVERIFY(prepareProceduralWorld(world));
        auto session = openFixtureWorld(world.path(), *context_);
        QVERIFY(session);
        const auto chunks = indexedChunks(session->loader());
        QVERIFY(chunks.size() >= 2);
        const auto deleted = chunks[0];
        const auto kept = chunks[1];

        const QRegion region(QRect(deleted.x, deleted.z, 1, 1));
        QVERIFY(ChunkOperator::deleteRegion(region, *session->loader(), deleted.dim));
        QVERIFY(!session->loader()->chunkCoords().contains(deleted));
        QVERIFY(session->loader()->chunkCoords().contains(kept));
        QVERIFY(!session->loader()->getRawChunk(deleted).has_value());
        session->close();
    }

    void deleteOutsideSelection() {
        TestWorld world;
        QVERIFY(prepareProceduralWorld(world));
        auto session = openFixtureWorld(world.path(), *context_);
        QVERIFY(session);

        int dimension = 0;
        std::vector<bl::chunk_pos> chunks;
        for (const auto& [dim, count] : session->loader()->chunkCoords().dimensionCounts()) {
            if (count < 2) continue;
            dimension = dim;
            chunks = indexedChunks(session->loader(), dim);
            break;
        }
        QVERIFY(chunks.size() >= 2);
        const auto kept = chunks.front();
        const QRegion keep_region(QRect(kept.x, kept.z, 1, 1));
        std::vector<bl::chunk_pos> affected_regions;
        QVERIFY(ChunkOperator::deleteOutsideRegion(keep_region, *session->loader(), dimension, &affected_regions));
        QVERIFY(session->loader()->chunkCoords().contains(kept));
        for (const auto& chunk : chunks) {
            if (chunk == kept) continue;
            QVERIFY(!session->loader()->chunkCoords().contains(chunk));
        }
        session->close();
    }

    void createVoid() {
        TestWorld world;
        QVERIFY(prepareProceduralWorld(world));
        auto session = openFixtureWorld(world.path(), *context_);
        QVERIFY(session);
        const auto chunks = indexedChunks(session->loader());
        QVERIFY(!chunks.empty());
        const auto target = chunks.front();

        QVERIFY(ChunkOperator::createVoid(QRegion(QRect(target.x, target.z, 1, 1)), *session->loader(), target.dim));
        const auto raw = session->loader()->getRawChunk(target);
        QVERIFY(raw.has_value());
        QVERIFY(std::all_of(raw->get_sub_chunks().begin(), raw->get_sub_chunks().end(),
                            [](const auto& entry) { return entry.second.empty(); }));
        QString error;
        QVERIFY2(commitSession(*session, &error), qPrintable(error));
        session->close();

        auto reopened = openFixtureWorld(world.path(), *context_);
        QVERIFY(reopened);
        const auto persisted = reopened->loader()->getRawChunk(target);
        QVERIFY(persisted.has_value());
        QVERIFY(std::all_of(persisted->get_sub_chunks().begin(), persisted->get_sub_chunks().end(),
                            [](const auto& entry) { return entry.second.empty(); }));
        reopened->close();
    }

    void setBiome() {
        QTemporaryDir directory;
        const QString world = testsupport::extractFixtureWorld(directory);
        auto session = openFixtureWorld(world, *context_);
        QVERIFY(session);
        const auto chunks = indexedChunks(session->loader());
        QVERIFY(!chunks.empty());
        const bl::chunk_pos target{0, 0, 0};
        const std::unique_ptr<bl::chunk> before(session->loader()->getChunk(target));
        QVERIFY(before);
        QCOMPARE(before->get_biome(0, 64, 0), bl::desert);
        QVERIFY(ChunkOperator::setRegionBiome(QRegion(QRect(target.x, target.z, 1, 1)), *session->loader(), bl::plains, target.dim));
        std::unique_ptr<bl::chunk> chunk(session->loader()->getChunk(target));
        QVERIFY(chunk);
        QCOMPARE(chunk->get_biome(0, 64, 0), bl::plains);
        QString error;
        QVERIFY2(commitSession(*session, &error), qPrintable(error));
        session->close();

        auto reopened = openFixtureWorld(world, *context_);
        QVERIFY(reopened);
        std::unique_ptr<bl::chunk> persisted(reopened->loader()->getChunk(target));
        QVERIFY(persisted);
        QCOMPARE(persisted->get_biome(0, 64, 0), bl::plains);
        reopened->close();
    }

    void copySelection() {
        TestWorld world;
        QVERIFY(prepareProceduralWorld(world));
        auto session = openFixtureWorld(world.path(), *context_);
        QVERIFY(session);
        const auto chunks = indexedChunks(session->loader());
        QVERIFY(!chunks.empty());
        QVERIFY(loadArea(*session, chunks.front()));

        auto* volume = session->voxelView();
        const QVector3D maximum = volume->voxelScene()->modelSize;
        QSignalSpy finished(volume, &BlockVolumeController::copyFinished);
        QSignalSpy failed(volume, &BlockVolumeController::copyFailed);
        QVERIFY(volume->copySelection(QVector3D(0, 0, 0), maximum, StructureExportOptions{}));
        QVERIFY(waitUntil([&] { return !volume->busy() && (finished.count() > 0 || failed.count() > 0); }));
        QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().first().toString()));

        const QByteArray copied = context_->binaryClipboard().read(BinaryClipboard::PayloadKind::Mcstructure);
        QVERIFY(!copied.isEmpty());
        QString error;
        QVERIFY2(McstructureVolumeSource::validate(copied, error), qPrintable(error));
        session->close();
    }

    void importStructure() {
        TestWorld world;
        QVERIFY(prepareProceduralWorld(world));
        auto session = openFixtureWorld(world.path(), *context_);
        QVERIFY(session);
        const auto chunks = indexedChunks(session->loader());
        QVERIFY(!chunks.empty());
        const auto target_chunk = chunks.front();
        const QByteArray raw = readStructure(QStringLiteral("small_all.mcstructure"));
        const auto structure =
            bl::parse_mcstructure(std::span(reinterpret_cast<const byte_t*>(raw.constData()), static_cast<size_t>(raw.size())));
        const bl::block_pos placement{target_chunk.x * 16, 0, target_chunk.z * 16};
        int last_progress = 0;
        const BlockVolumeMutationResult result =
            BlockVolumeOperator::importMcstructureIntoWorld(structure, placement, *session->loader(), target_chunk.dim, true, true,
                                                            [&last_progress](int progress) { last_progress = progress; });
        QVERIFY2(result.success, qPrintable(result.error));
        QCOMPARE(last_progress, 100);
        QVERIFY(session->loader()->isDirty());

        QString error;
        QVERIFY2(commitSession(*session, &error), qPrintable(error));
        session->close();

        auto reopened = openFixtureWorld(world.path(), *context_);
        QVERIFY(reopened);
        std::map<std::pair<int, int>, std::unique_ptr<bl::chunk>> chunk_cache;
        for (int layer = 0; layer < static_cast<int>(structure.layer_count()); ++layer) {
            for (int x = 0; x < structure.size_x(); ++x) {
                for (int y = 0; y < structure.size_y(); ++y) {
                    for (int z = 0; z < structure.size_z(); ++z) {
                        const auto* entry = structure.block_at(layer, x, y, z);
                        if (!entry) continue;
                        const bl::block_pos world_position{placement.x + x, placement.y + y, placement.z + z};
                        const auto edited_chunk = world_position.to_chunk_pos();
                        const auto cache_key = std::pair{edited_chunk.x, edited_chunk.z};
                        auto& chunk = chunk_cache[cache_key];
                        if (!chunk)
                            chunk.reset(reopened->loader()->getChunk(bl::chunk_pos(edited_chunk.x, edited_chunk.z, target_chunk.dim)));
                        QVERIFY(chunk);
                        QCOMPARE(chunk->get_block_name(world_position.x - edited_chunk.x * 16, world_position.y,
                                                       world_position.z - edited_chunk.z * 16, layer),
                                 entry->name);
                    }
                }
            }
        }
        reopened->close();
    }

    void pasteStructure() {
        TestWorld world;
        QVERIFY(prepareProceduralWorld(world));
        auto session = openFixtureWorld(world.path(), *context_);
        QVERIFY(session);
        const auto chunks = indexedChunks(session->loader());
        QVERIFY(!chunks.empty());
        QVERIFY(loadArea(*session, chunks.front()));

        const QByteArray raw = readStructure(QStringLiteral("small_all.mcstructure"));
        QVERIFY(context_->binaryClipboard().write(BinaryClipboard::PayloadKind::Mcstructure, raw));
        auto* volume = session->voxelView();
        QSignalSpy failed(volume, &BlockVolumeController::importFailed);
        QVERIFY(volume->pasteStructure());
        QVERIFY(waitUntil([&] { return !volume->busy() && (volume->importPreviewActive() || !failed.isEmpty()); }));
        QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().first().toString()));
        QVERIFY(volume->importPreviewActive());
        volume->cancelImport();
        QVERIFY(!volume->importPreviewActive());
        session->close();
    }

    void pasteStructure_preservesUndefinedAndHonorsOverwrite_data() {
        QTest::addColumn<bool>("overwrite");
        QTest::newRow("keep existing blocks") << false;
        QTest::newRow("overwrite existing blocks") << true;
    }

    void pasteStructure_preservesUndefinedAndHonorsOverwrite() {
        QFETCH(bool, overwrite);
        bl::nbt::compound_tag air("");
        air.put(new bl::nbt::string_tag("name", "minecraft:air"));
        bl::nbt::compound_tag chest("");
        chest.put(new bl::nbt::string_tag("name", "minecraft:chest"));
        bl::nbt::compound_tag stone("");
        stone.put(new bl::nbt::string_tag("name", "minecraft:stone"));
        bl::nbt::compound_tag chest_entity("");
        chest_entity.put(new bl::nbt::string_tag("id", "Chest"));

        const bl::chunk_pos chunk_pos{-2, 3, 0};
        constexpr int x = 2;
        constexpr int y = 5;
        constexpr int z = 4;
        bl::chunk existing(chunk_pos);
        for (int offset = 0; offset < 3; ++offset) {
            existing.set_block(x + offset, y, z, &chest);
            existing.set_block_entity(x + offset, y, z, &chest_entity);
        }
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        auto raw_chunk = existing.serialize();
        raw_chunk.set_block_entities(existing.block_entities());
        QVERIFY(world.putChunk(raw_chunk));
        QVERIFY(world.close());

        bl::mcstructure_builder builder({4, 1, 1}, {100, 8, -200});
        builder.set_block({0, 0, 0}, &air);
        // Position 1 is undefined and must leave the destination untouched.
        builder.set_block({2, 0, 0}, &stone);
        builder.set_block({3, 0, 0}, &chest);
        builder.set_block_entity({3, 0, 0}, &chest_entity);
        const QByteArray payload = QByteArray::fromStdString(builder.build().serialize());

        auto session = openFixtureWorld(world.path(), *context_);
        QVERIFY(session);
        const std::unique_ptr<bl::chunk> before(session->loader()->getChunk(chunk_pos));
        QVERIFY(before);
        QCOMPARE(before->block_entities().size(), std::size_t{3});
        QVERIFY(loadArea(*session, chunk_pos));
        auto* volume = session->voxelView();
        QSignalSpy failed(volume, &BlockVolumeController::importFailed);
        QVERIFY(context_->binaryClipboard().write(BinaryClipboard::PayloadKind::Mcstructure, payload));
        QVERIFY(volume->pasteStructure());
        QTRY_VERIFY_WITH_TIMEOUT(!volume->busy(), kTimeoutMs);
        QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().first().toString()));
        QVERIFY(volume->importPreviewActive());
        QVERIFY(!session->isDirty());

        const QVector3D world_position(chunk_pos.x * 16 + x, y, chunk_pos.z * 16 + z);
        const QVector3D minimum = world_position - volume->voxelScene()->origin;
        QSignalSpy imported(volume, &BlockVolumeController::importFinished);
        QVERIFY(volume->commitImport(minimum, minimum + QVector3D(4, 1, 1), false, overwrite));
        QTRY_VERIFY_WITH_TIMEOUT(!volume->busy(), kTimeoutMs);
        QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().first().toString()));
        QCOMPARE(imported.count(), 1);
        QVERIFY(!volume->importPreviewActive());
        QVERIFY(session->isDirty());
        QString error;
        QVERIFY2(commitSession(*session, &error), qPrintable(error));
        session->close();

        auto reopened = openFixtureWorld(world.path(), *context_);
        QVERIFY(reopened);
        const std::unique_ptr<bl::chunk> edited(reopened->loader()->getChunk(chunk_pos));
        QVERIFY(edited);
        QCOMPARE(edited->is_block_column_non_air(x, y, z), !overwrite);
        if (!overwrite) QCOMPARE(edited->get_block_name(x, y, z), std::string_view("minecraft:chest"));
        QCOMPARE(edited->get_block_name(x + 1, y, z), std::string_view("minecraft:chest"));
        QCOMPARE(edited->get_block_name(x + 2, y, z), std::string_view(overwrite ? "minecraft:stone" : "minecraft:chest"));
        QCOMPARE(edited->get_block_name(x + 3, y, z), std::string_view("minecraft:chest"));

        QList<int> entity_offsets;
        for (const auto* entity : edited->block_entities()) {
            bl::block_pos position;
            QVERIFY(bl::read_block_entity_pos(entity, position));
            QCOMPARE(position.y, y);
            QCOMPARE(position.z, chunk_pos.z * 16 + z);
            entity_offsets.append(position.x - (chunk_pos.x * 16 + x));
        }
        std::ranges::sort(entity_offsets);
        const QList<int> expected_entities = overwrite ? QList<int>{1, 3} : QList<int>{0, 1, 2, 3};
        QCOMPARE(entity_offsets, expected_entities);
    }

    void exportSelection() {
        QTemporaryDir directory;
        TestWorld world;
        QVERIFY(prepareProceduralWorld(world));
        auto session = openFixtureWorld(world.path(), *context_);
        QVERIFY(session);
        const auto chunks = indexedChunks(session->loader());
        QVERIFY(!chunks.empty());
        QVERIFY(loadArea(*session, chunks.front()));

        auto* volume = session->voxelView();
        const QUrl output = QUrl::fromLocalFile(directory.filePath(QStringLiteral("selection.mcstructure")));
        QSignalSpy finished(volume, &BlockVolumeController::exportFinished);
        QVERIFY(volume->exportMcstructure(output, QVector3D(0, 0, 0), volume->voxelScene()->modelSize, StructureExportOptions{}));
        QVERIFY(waitUntil([&] { return !volume->busy() && !finished.isEmpty(); }));
        QCOMPARE(finished.first().at(1).toString(), QString());

        QFile file(output.toLocalFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QString error;
        QVERIFY2(McstructureVolumeSource::validate(file.readAll(), error), qPrintable(error));
        session->close();
    }

   private:
    std::unique_ptr<AppContext> context_;
};

QTEST_MAIN(TstBlockVolume)
#include "tst_blockvolume.moc"

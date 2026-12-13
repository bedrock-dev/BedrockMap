// World session (P0): WorldSession / WorkspaceSession / ChunkStorage.
// Test items are listed in test/README.md.

#include <QFile>
#include <QSignalSpy>
#include <QtTest>
#include <array>
#include <atomic>

#include "base/appcontext.h"
#include "controller/globaldatacontroller.h"
#include "controller/worldsession.h"
#include "io/localenv.h"
#include "loader/asynclevelloader.h"
#include "loader/chunkstorage.h"
#include "nbt.h"
#include "support/testsupport.h"
#include "support/testworld.h"

namespace {
    /// Opening reads LevelDB and builds the chunk index on worker threads.
    constexpr int kOpenTimeoutMs = 60000;

    class FailNextLogAppendEnv final : public leveldb::EnvWrapper {
       public:
        using leveldb::EnvWrapper::EnvWrapper;

        void failNextAppend() { fail_append_.store(true); }

        leveldb::Status NewWritableFile(const std::string& path, leveldb::WritableFile** file) override {
            const auto status = target()->NewWritableFile(path, file);
            if (status.ok() && path.ends_with(".log")) *file = new LogFile(*file, fail_append_);
            return status;
        }

        leveldb::Status NewAppendableFile(const std::string& path, leveldb::WritableFile** file) override {
            const auto status = target()->NewAppendableFile(path, file);
            if (status.ok() && path.ends_with(".log")) *file = new LogFile(*file, fail_append_);
            return status;
        }

       private:
        class LogFile final : public leveldb::WritableFile {
           public:
            LogFile(leveldb::WritableFile* file, std::atomic_bool& fail_append) : file_(file), fail_append_(fail_append) {}

            leveldb::Status Append(const leveldb::Slice& data) override {
                if (fail_append_.exchange(false)) return leveldb::Status::IOError("Injected log append failure");
                return file_->Append(data);
            }
            leveldb::Status Close() override { return file_->Close(); }
            leveldb::Status Flush() override { return file_->Flush(); }
            leveldb::Status Sync() override { return file_->Sync(); }

           private:
            std::unique_ptr<leveldb::WritableFile> file_;
            std::atomic_bool& fail_append_;
        };

        std::atomic_bool fail_append_{false};
    };

    GlobalDataSection* findSection(GlobalDataController* data, const QString& title) {
        for (const QVariant& value : data->sections()) {
            auto* object = qvariant_cast<QObject*>(value);
            auto* section = qobject_cast<GlobalDataSection*>(object);
            if (section && section->title() == title) return section;
        }
        return nullptr;
    }
}  // namespace

class TstWorldSession : public QObject {
    Q_OBJECT

   private slots:
    void initTestCase() { context_ = std::make_unique<AppContext>(); }
    void cleanupTestCase() { context_.reset(); }

    void open_fixtureWorld() {
        QTemporaryDir dir;
        QString error;
        const QString world = testsupport::extractFixtureWorld(dir, &error);
        QVERIFY2(!world.isEmpty(), qPrintable(error));

        WorldSession session(world, QStringLiteral("Fixture"), *context_);
        QSignalSpy opened(&session, &WorldSession::opened);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));
        QCOMPARE(opened.count(), 1);
        QCOMPARE(session.openError(), WorldSession::OpenError::None);
        QVERIFY(session.errorMessage().isEmpty());
        QVERIFY(session.loader() != nullptr);
        QVERIFY(!session.isDirty());
        QVERIFY(session.canSave());

        // A second open() on an opened session is a no-op.
        session.open();
        QCOMPARE(opened.count(), 1);
        session.close();
    }

    void open_invalidPath() {
        QTemporaryDir dir;
        WorldSession session(dir.filePath(QStringLiteral("missing-world")), QStringLiteral("Missing"), *context_);
        QSignalSpy opened(&session, &WorldSession::opened);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.failed() || session.ready(), kOpenTimeoutMs);
        QVERIFY(session.failed());
        QVERIFY(session.openError() != WorldSession::OpenError::None);
        QVERIFY(!session.errorMessage().isEmpty());
        QCOMPARE(opened.count(), 0);
        QVERIFY(!session.canSave());
    }

    void open_notAWorld() {
        QTemporaryDir dir;
        // An existing directory without level.dat or db is not a world.
        WorldSession session(dir.path(), QStringLiteral("Empty"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.failed() || session.ready(), kOpenTimeoutMs);
        QVERIFY(session.failed());
        QVERIFY(!session.errorMessage().isEmpty());
    }

    void close_releasesDb() {
        QTemporaryDir dir;
        const QString world = testsupport::extractFixtureWorld(dir);
        QVERIFY(!world.isEmpty());
        {
            WorldSession first(world, QStringLiteral("First"), *context_);
            QSignalSpy closed(&first, &WorldSession::closed);
            first.open();
            QTRY_VERIFY_WITH_TIMEOUT(first.ready() || first.failed(), kOpenTimeoutMs);
            QVERIFY(!first.failed());
            first.close();
            QCOMPARE(closed.count(), 1);
            QVERIFY(first.loader() == nullptr);
        }
        // LevelDB holds a lock while open; a new session can open only after close.
        WorldSession second(world, QStringLiteral("Second"), *context_);
        second.open();
        QTRY_VERIFY_WITH_TIMEOUT(second.ready() || second.failed(), kOpenTimeoutMs);
        QVERIFY2(!second.failed(), qPrintable(second.errorMessage()));
        second.close();
    }

    void open_lockedByOtherSession() {
        QTemporaryDir dir;
        const QString world = testsupport::extractFixtureWorld(dir);
        WorldSession first(world, QStringLiteral("First"), *context_);
        first.open();
        QTRY_VERIFY_WITH_TIMEOUT(first.ready() || first.failed(), kOpenTimeoutMs);
        QVERIFY(!first.failed());

        WorldSession second(world, QStringLiteral("Second"), *context_);
        second.open();
        QTRY_VERIFY_WITH_TIMEOUT(second.ready() || second.failed(), kOpenTimeoutMs);
        QVERIFY(second.failed());
        QCOMPARE(second.openError(), WorldSession::OpenError::DatabaseUnavailable);
        first.close();
    }

    void open_loadsGlobalData() {
        QTemporaryDir dir;
        const QString world = testsupport::extractFixtureWorld(dir);
        WorldSession session(world, QStringLiteral("Fixture"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY(!session.failed());
        // Global data loads after the database opens; level.dat is always present.
        QTRY_VERIFY_WITH_TIMEOUT(!session.globalData()->sections().isEmpty(), kOpenTimeoutMs);
        session.close();
    }

    void generatedWorld_opens() {
        TestWorld world(QStringLiteral("Generated"));
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.putRaw("test-key", "test-value"));
        QVERIFY(world.close());

        WorldSession session(world.path(), QStringLiteral("Generated"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));
        QVERIFY(session.loader() != nullptr);

        std::string value;
        QVERIFY(session.loader()->level().load_raw("test-key", value));
        QCOMPARE(value, std::string("test-value"));
        session.close();
    }

    void generatedWorld_loadsGlobalNbt() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        bl::nbt::compound_tag root("AutonomousEntities");
        root.put(new bl::nbt::int_tag("EntityCount", 7));
        QVERIFY(world.putNbt("AutonomousEntities", root));
        QVERIFY(world.close());

        WorldSession session(world.path(), QStringLiteral("Generated"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));
        QTRY_VERIFY_WITH_TIMEOUT(session.globalData()->loaded(), kOpenTimeoutMs);

        GlobalDataSection* other = findSection(session.globalData(), QStringLiteral("Other"));
        QVERIFY(other);
        QCOMPARE(other->count(), 1);
        session.close();
    }

    void generatedWorld_loadsGlobalSections() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));

        bl::nbt::compound_tag other_root("AutonomousEntities");
        other_root.put(new bl::nbt::int_tag("EntityCount", 7));
        QVERIFY(world.putNbt("AutonomousEntities", other_root));

        bl::nbt::compound_tag portal_root("portals");
        portal_root.put(new bl::nbt::int_tag("Count", 1));
        QVERIFY(world.putNbt("portals", portal_root));

        bl::nbt::compound_tag map_root("map_1");
        map_root.put(new bl::nbt::int_tag("mapId", 1));
        QVERIFY(world.putNbt("map_1", map_root));

        bl::nbt::compound_tag player_root("player_00000000-0000-0000-0000-000000000001");
        player_root.put(new bl::nbt::string_tag("ServerId", "player_00000000-0000-0000-0000-000000000001"));
        QVERIFY(world.putNbt("player_00000000-0000-0000-0000-000000000001", player_root));

        QFile structureFile(testsupport::levelDataPath(QStringLiteral("mcstructures/test.mcstructure")));
        QVERIFY(structureFile.open(QIODevice::ReadOnly));
        QVERIFY(world.putStructure("castle", structureFile.readAll()));
        QVERIFY(world.close());

        WorldSession session(world.path(), QStringLiteral("Generated"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));
        QTRY_VERIFY_WITH_TIMEOUT(session.globalData()->loaded(), kOpenTimeoutMs);

        const auto count = [&session](const QString& title) {
            GlobalDataSection* section = findSection(session.globalData(), title);
            return section ? section->count() : -1;
        };
        QCOMPARE(count(QStringLiteral("Other")), 1);
        QCOMPARE(count(QStringLiteral("Portals")), 1);
        QCOMPARE(count(QStringLiteral("Maps")), 1);
        QCOMPARE(count(QStringLiteral("Players")), 1);
        QCOMPARE(count(QStringLiteral("Structures")), 1);
        session.close();
    }

    void generatedWorld_indexesChunkKeys() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.putChunkKey(bl::chunk_pos{0, 0, 0}));
        QVERIFY(world.putChunkKey(bl::chunk_pos{0, 1, 0}));
        QVERIFY(world.close());

        WorldSession session(world.path(), QStringLiteral("Generated"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));
        QCOMPARE(session.indexedChunks(), qulonglong{2});
        QVERIFY(session.scannedKeys() >= session.indexedChunks());
        session.close();
    }

    void generatedWorld_commitReopen() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        bl::nbt::compound_tag root("AutonomousEntities");
        root.put(new bl::nbt::int_tag("EntityCount", 7));
        QVERIFY(world.putNbt("AutonomousEntities", root));
        QVERIFY(world.close());

        {
            WorldSession session(world.path(), QStringLiteral("Generated"), *context_);
            session.open();
            QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kOpenTimeoutMs);
            QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));
            QTRY_VERIFY_WITH_TIMEOUT(session.globalData()->loaded(), kOpenTimeoutMs);

            auto* other = dynamic_cast<GlobalNbtSection*>(findSection(session.globalData(), QStringLiteral("Other")));
            QVERIFY(other);
            QCOMPARE(other->count(), 1);
            QVERIFY(other->document()->removeItem(0));
            QTRY_VERIFY(session.isDirty());

            QSignalSpy saved(&session, &WorldSession::saved);
            QSignalSpy saveFailed(&session, &WorldSession::saveFailed);
            QVERIFY(session.commit());
            QTRY_VERIFY_WITH_TIMEOUT(saved.count() > 0 || saveFailed.count() > 0, kOpenTimeoutMs);
            QVERIFY2(saved.count() == 1, qPrintable(saveFailed.isEmpty() ? QString{} : saveFailed.first().first().toString()));
            QTRY_VERIFY(!session.isDirty());
            session.close();
        }

        WorldSession reopened(world.path(), QStringLiteral("Generated"), *context_);
        reopened.open();
        QTRY_VERIFY_WITH_TIMEOUT(reopened.ready() || reopened.failed(), kOpenTimeoutMs);
        QVERIFY2(!reopened.failed(), qPrintable(reopened.errorMessage()));
        QTRY_VERIFY_WITH_TIMEOUT(reopened.globalData()->loaded(), kOpenTimeoutMs);
        GlobalDataSection* other = findSection(reopened.globalData(), QStringLiteral("Other"));
        QVERIFY(other);
        QCOMPARE(other->count(), 0);
        reopened.close();
    }

    void chunkStorage_commitBatch() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        const bl::chunk_pos inserted{-3, 5, 0};
        const bl::chunk_pos removed{6, -2, 0};
        QVERIFY(world.putChunk(makeProceduralChunk(removed)));
        QVERIFY(world.putRaw("global_remove", "old"));
        QVERIFY(world.close());

        ChunkStorage storage;
        QVERIFY(storage.open(world.path().toStdString(), {}));
        QVERIFY(storage.getRawChunk(removed).has_value());
        const std::array chunks{makeProceduralChunk(inserted)};
        const std::array deletions{removed};
        storage.putRawChunks(chunks);
        storage.putMissingChunks(deletions);
        QVERIFY(storage.isDirty());

        const std::unordered_map<std::string, std::string> global_edits{{"global_insert", "new value"}, {"global_remove", {}}};
        const auto result = storage.commit(global_edits);
        QVERIFY2(result.success, qPrintable(result.error));
        QVERIFY(!storage.isDirty());
        storage.close();

        ChunkStorage reopened;
        QVERIFY(reopened.open(world.path().toStdString(), {}));
        const auto chunk = reopened.getRawChunk(inserted);
        QVERIFY(chunk.has_value());
        QCOMPARE(chunk->get_y_range(), chunks.front().get_y_range());
        for (const auto& [y, expected] : chunks.front().get_sub_chunks()) {
            QCOMPARE(chunk->get_sub_chunk(y), std::string_view(expected));
        }
        QVERIFY(!reopened.getRawChunk(removed).has_value());
        std::string value;
        QVERIFY(reopened.level().load_raw("global_insert", value));
        QCOMPARE(value, std::string("new value"));
        QVERIFY(!reopened.level().load_raw("global_remove", value));
    }

    void chunkStorage_writeFailureRetainsEdits() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        const bl::chunk_pos pos{-3, 7, 0};
        QVERIFY(world.putChunk(makeProceduralChunk(pos)));
        QVERIFY(world.putRaw("failure_marker", "before"));
        QVERIFY(world.close());

        io::LocalEnv native_env;
        const auto env = std::make_shared<FailNextLogAppendEnv>(&native_env);
        ChunkStorage storage;
        const std::string path = world.path().toStdString();
        QVERIFY(storage.open(path, {}, env));
        const std::array deletions{pos};
        storage.putMissingChunks(deletions);
        const auto staged_counts = storage.chunkModifyCounts();
        const std::unordered_map<std::string, std::string> global_edits{{"failure_marker", "after"}};
        env->failNextAppend();

        const auto failed = storage.commit(global_edits);
        QVERIFY(!failed.success);
        QVERIFY2(failed.error.contains(QStringLiteral("Injected log append failure")), qPrintable(failed.error));
        QVERIFY(storage.isDirty());
        QCOMPARE(storage.chunkModifyCounts(), staged_counts);
        QVERIFY(!storage.getRawChunk(pos).has_value());
        storage.close();

        QVERIFY(storage.open(path, {}, env));
        bl::raw_chunk on_disk(pos);
        QVERIFY(on_disk.read(storage.level()));
        std::string value;
        QVERIFY(storage.level().load_raw("failure_marker", value));
        QCOMPARE(value, std::string("before"));
        const auto retried = storage.commit(global_edits);
        QVERIFY2(retried.success, qPrintable(retried.error));
        QVERIFY(!storage.isDirty());
        storage.close();

        QVERIFY(storage.open(path, {}, env));
        QVERIFY(!storage.getRawChunk(pos).has_value());
        QVERIFY(storage.level().load_raw("failure_marker", value));
        QCOMPARE(value, std::string("after"));
    }

   private:
    std::unique_ptr<AppContext> context_;
};

QTEST_MAIN(TstWorldSession)
#include "tst_worldsession.moc"

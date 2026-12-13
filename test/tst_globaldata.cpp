// GlobalDataController loading, collection and persistence.

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QSignalSpy>
#include <QtTest>
#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <random>

#include "base/appcontext.h"
#include "controller/globaldatacontroller.h"
#include "controller/worldsession.h"
#include "loader/asynclevelloader.h"
#include "loader/worldsource.h"
#include "nbt.h"
#include "support/testsupport.h"
#include "support/testworld.h"

namespace {
    constexpr int kTimeoutMs = 60000;
    const QString PLAYER_KEY = QStringLiteral("player_00000000-0000-0000-0000-000000000001");
    const QString VILLAGE_UUID = QStringLiteral("00000000-0000-0000-0000-000000000002");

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

    GlobalDataSection* findSection(GlobalDataController* data, const QString& title) {
        for (const QVariant& value : data->sections()) {
            auto* object = qvariant_cast<QObject*>(value);
            auto* section = qobject_cast<GlobalDataSection*>(object);
            if (section && section->title() == title) return section;
        }
        return nullptr;
    }

    GlobalNbtSection* findNbtSection(GlobalDataController* data, const QString& title) {
        return dynamic_cast<GlobalNbtSection*>(findSection(data, title));
    }

    int rowForKey(NbtTreeModel* model, const QString& key) {
        for (int row = 0; row < model->count(); ++row) {
            if (model->data(model->index(row), NbtTreeModel::KeyRole).toString() == key) return row;
        }
        return -1;
    }

    bool removeFirstRecord(GlobalDataController* data, const QString& title) {
        auto* section = findNbtSection(data, title);
        return section && section->count() > 0 && section->document()->removeItem(0);
    }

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

    bool populateGlobalData(TestWorld& world) {
        bl::nbt::compound_tag other("AutonomousEntities");
        other.put(new bl::nbt::int_tag("EntityCount", 1));
        if (!world.putNbt("AutonomousEntities", other)) return false;

        bl::nbt::compound_tag portals("portals");
        portals.put(new bl::nbt::int_tag("Count", 1));
        if (!world.putNbt("portals", portals)) return false;

        bl::nbt::compound_tag map("map_1");
        map.put(new bl::nbt::int_tag("mapId", 1));
        if (!world.putNbt("map_1", map)) return false;

        bl::nbt::compound_tag player(PLAYER_KEY.toStdString());
        player.put(new bl::nbt::string_tag("ServerId", PLAYER_KEY.toStdString()));
        if (!world.putNbt(PLAYER_KEY.toStdString(), player)) return false;

        const auto key = testsupport::makeVillageKey(VILLAGE_UUID.toStdString(), "INFO");
        bl::nbt::compound_tag village(key);
        village.put(new bl::nbt::int_tag("X0", 0));
        village.put(new bl::nbt::int_tag("Z0", 0));
        village.put(new bl::nbt::int_tag("X1", 15));
        village.put(new bl::nbt::int_tag("Z1", 15));
        return world.putNbt(key, village);
    }
}  // namespace

class TstGlobalData : public QObject {
    Q_OBJECT

   private slots:
    void initTestCase() { context_ = std::make_unique<AppContext>(); }
    void cleanupTestCase() { context_.reset(); }

    void load_sections() {
        TestWorld world;
        QVERIFY(world.valid());
        QVERIFY(populateGlobalData(world));
        QVERIFY(world.close());

        WorldSession session(world.path(), QStringLiteral("Global"), *context_);
        session.open();
        QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));
        QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));

        const auto count = [&](const QString& title) {
            auto* section = findSection(session.globalData(), title);
            return section ? section->count() : -1;
        };
        QCOMPARE(count(QStringLiteral("level.dat")), 1);
        QCOMPARE(count(QStringLiteral("Other")), 1);
        QCOMPARE(count(QStringLiteral("Portals")), 1);
        QCOMPARE(count(QStringLiteral("Maps")), 1);
        QCOMPARE(count(QStringLiteral("Players")), 1);
        QCOMPARE(count(QStringLiteral("Villages")), 1);
        session.close();
    }

    void load_absentKeys() {
        TestWorld world;
        QVERIFY(world.close());
        WorldSession session(world.path(), QStringLiteral("Empty"), *context_);
        session.open();
        QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
        QVERIFY(!session.failed());
        QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));
        QVERIFY(session.globalData()->error().isEmpty());

        for (const auto title : {QStringLiteral("Other"), QStringLiteral("Portals"), QStringLiteral("Maps"), QStringLiteral("Players"),
                                 QStringLiteral("Villages"), QStringLiteral("Structures")}) {
            auto* section = findSection(session.globalData(), title);
            QVERIFY2(section, qPrintable(title));
            QCOMPARE(section->count(), 0);
        }
        session.close();
    }

    void levelDat_editSave() {
        TestWorld world;
        QVERIFY(world.close());
        {
            WorldSession session(world.path(), QStringLiteral("Level dat"), *context_);
            session.open();
            QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
            QVERIFY(!session.failed());
            QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));
            auto* section = findNbtSection(session.globalData(), QStringLiteral("level.dat"));
            QVERIFY(section);
            const int row = rowForKey(section->document()->treeModel(), QStringLiteral("LevelName"));
            QVERIFY(row >= 0);
            QVERIFY(section->document()->treeModel()->updateNode(row, QStringLiteral("LevelName"), QStringLiteral("Renamed")));
            QVERIFY(session.isDirty());
            QString error;
            QVERIFY2(commitSession(session, &error), qPrintable(error));
            session.close();
        }
        QCOMPARE(readWorldMetadata(world.path()).levelName, std::string("Renamed"));
    }

    void levelDat_writeFailureRetainsEditsForRetry() {
        TestWorld world(QStringLiteral("Before"));
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        const bl::chunk_pos pos{-2, 3, 0};
        QVERIFY(world.putChunk(makeProceduralChunk(pos)));
        QVERIFY(world.close());

        WorldSession session(world.path(), QStringLiteral("Generated"), *context_);
        session.open();
        QTRY_VERIFY_WITH_TIMEOUT(session.ready() || session.failed(), kTimeoutMs);
        QVERIFY2(!session.failed(), qPrintable(session.errorMessage()));
        QTRY_VERIFY_WITH_TIMEOUT(session.globalData()->loaded(), kTimeoutMs);
        auto* section = findNbtSection(session.globalData(), QStringLiteral("level.dat"));
        QVERIFY(section);
        auto* tree = section->document()->treeModel();
        const QString name_key = QStringLiteral("LevelName");
        const int row = rowForKey(tree, name_key);
        QVERIFY(row >= 0);
        QVERIFY(tree->updateNode(row, name_key, QStringLiteral("After")));
        const std::array deleted{pos};
        QVERIFY(session.loader()->deleteChunks(deleted));
        QVERIFY(session.isDirty());
        bl::raw_chunk disk_chunk(pos);
        QVERIFY(disk_chunk.read(session.loader()->level()));

        QDir directory(world.path());
        const QString level_dat = QStringLiteral("level.dat");
        const QString backup = QStringLiteral("level.dat.backup");
        QVERIFY(directory.rename(level_dat, backup));
        QVERIFY(directory.mkdir(level_dat));
        QSignalSpy saved(&session, &WorldSession::saved);
        QSignalSpy failed(&session, &WorldSession::saveFailed);
        QVERIFY(session.commit());
        QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty() || !failed.isEmpty(), kTimeoutMs);
        QCOMPARE(saved.count(), 0);
        QCOMPARE(failed.count(), 1);
        QVERIFY(session.isDirty());
        QVERIFY(section->document()->dirty());
        QVERIFY(session.loader()->isDirty());
        QVERIFY(!disk_chunk.read(session.loader()->level()));

        QVERIFY(directory.rmdir(level_dat));
        QVERIFY(directory.rename(backup, level_dat));
        QCOMPARE(readWorldMetadata(world.path()).levelName, std::string("Before"));
        QString error;
        QVERIFY2(commitSession(session, &error), qPrintable(error));
        QVERIFY(!session.isDirty());
        QCOMPARE(failed.count(), 1);
        session.close();

        WorldSession reopened(world.path(), QStringLiteral("Generated"), *context_);
        reopened.open();
        QTRY_VERIFY_WITH_TIMEOUT(reopened.ready() || reopened.failed(), kTimeoutMs);
        QVERIFY2(!reopened.failed(), qPrintable(reopened.errorMessage()));
        QCOMPARE(readWorldMetadata(world.path()).levelName, std::string("After"));
        QVERIFY(!reopened.loader()->getRawChunk(pos).has_value());
    }

    void globalNbt_modifyRoundTrip() {
        TestWorld world;
        bl::nbt::compound_tag root("AutonomousEntities");
        root.put(new bl::nbt::int_tag("EntityCount", 1));
        root.put(new bl::nbt::string_tag("Label", "before"));
        QVERIFY(world.putNbt("AutonomousEntities", root));
        QVERIFY(world.close());

        {
            WorldSession session(world.path(), QStringLiteral("Global NBT"), *context_);
            session.open();
            QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
            QVERIFY(!session.failed());
            QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));
            auto* other = findNbtSection(session.globalData(), QStringLiteral("Other"));
            QVERIFY(other);
            NbtTreeModel* tree = other->document()->treeModel();
            const int count_row = rowForKey(tree, QStringLiteral("EntityCount"));
            const int label_row = rowForKey(tree, QStringLiteral("Label"));
            QVERIFY(count_row >= 0);
            QVERIFY(label_row >= 0);
            QVERIFY(tree->updateNode(count_row, QStringLiteral("EntityCount"), QStringLiteral("23")));
            QVERIFY(tree->updateNode(label_row, QStringLiteral("Label"), QStringLiteral("after")));
            QString error;
            QVERIFY2(commitSession(session, &error), qPrintable(error));
            session.close();
        }

        WorldSession reopened(world.path(), QStringLiteral("Global NBT"), *context_);
        reopened.open();
        QVERIFY(waitUntil([&] { return reopened.ready() || reopened.failed(); }));
        QVERIFY(!reopened.failed());
        QVERIFY(waitUntil([&] { return reopened.globalData()->loaded(); }));
        auto* other = findNbtSection(reopened.globalData(), QStringLiteral("Other"));
        QVERIFY(other);
        auto item = other->document()->itemCopy(0);
        QVERIFY(item);
        const auto* count = item->get("EntityCount");
        const auto* label = item->get("Label");
        QVERIFY(count && count->type() == bl::nbt::Int);
        QVERIFY(label && label->type() == bl::nbt::String);
        QCOMPARE(count->as<const bl::nbt::int_tag*>()->value, 23);
        QCOMPARE(label->as<const bl::nbt::string_tag*>()->value, std::string("after"));
        reopened.close();
    }

    void players_editSave() {
        TestWorld world;
        QVERIFY(populateGlobalData(world));
        QVERIFY(world.close());
        {
            WorldSession session(world.path(), QStringLiteral("Players"), *context_);
            session.open();
            QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
            QVERIFY(!session.failed());
            QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));
            QVERIFY(removeFirstRecord(session.globalData(), QStringLiteral("Players")));
            QString error;
            QVERIFY2(commitSession(session, &error), qPrintable(error));
            session.close();
        }
        WorldSession reopened(world.path(), QStringLiteral("Players"), *context_);
        reopened.open();
        QVERIFY(waitUntil([&] { return reopened.ready() || reopened.failed(); }));
        QVERIFY(!reopened.failed());
        QVERIFY(waitUntil([&] { return reopened.globalData()->loaded(); }));
        QCOMPARE(findSection(reopened.globalData(), QStringLiteral("Players"))->count(), 0);
        reopened.close();
    }

    void maps_editSave() {
        TestWorld world;
        QVERIFY(populateGlobalData(world));
        QVERIFY(world.close());
        {
            WorldSession session(world.path(), QStringLiteral("Maps"), *context_);
            session.open();
            QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
            QVERIFY(!session.failed());
            QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));
            QVERIFY(removeFirstRecord(session.globalData(), QStringLiteral("Maps")));
            QString error;
            QVERIFY2(commitSession(session, &error), qPrintable(error));
            session.close();
        }
        WorldSession reopened(world.path(), QStringLiteral("Maps"), *context_);
        reopened.open();
        QVERIFY(waitUntil([&] { return reopened.ready() || reopened.failed(); }));
        QVERIFY(!reopened.failed());
        QVERIFY(waitUntil([&] { return reopened.globalData()->loaded(); }));
        QCOMPARE(findSection(reopened.globalData(), QStringLiteral("Maps"))->count(), 0);
        reopened.close();
    }

    void villages_editSave_data() {
        QTest::addColumn<QString>("dimension");
        QTest::newRow("legacy overworld key") << QString{};
        QTest::newRow("explicit overworld key") << QStringLiteral("Overworld");
        QTest::newRow("nether key") << QStringLiteral("Nether");
        QTest::newRow("end key") << QStringLiteral("TheEnd");
    }

    void villages_editSave() {
        QFETCH(QString, dimension);
        const auto uuid = VILLAGE_UUID.toStdString();
        const auto raw_dimension = dimension.toStdString();
        const auto raw_key = testsupport::makeVillageKey(uuid, "INFO", raw_dimension);
        bl::nbt::compound_tag data("");
        data.put(new bl::nbt::int_tag("Marker", 1));
        data.put(new bl::nbt::int_tag("X0", -16));
        data.put(new bl::nbt::int_tag("Z0", 32));
        data.put(new bl::nbt::int_tag("X1", -1));
        data.put(new bl::nbt::int_tag("Z1", 47));
        TestWorld world;
        QVERIFY(world.putNbt(raw_key, data));
        std::unordered_map<std::string, std::string> retained{
            {testsupport::makeVillageKey(uuid, "POI", raw_dimension), data.serialize()},
        };
        if (!dimension.isEmpty()) {
            // A legacy key can share the same UUID and record type as a qualified key.
            retained.emplace(testsupport::makeVillageKey(uuid, "INFO"), data.serialize());
        }
        std::mt19937 random(20261213);
        const std::array dimensions{"", "Overworld", "Nether", "TheEnd"};
        const std::array types{"INFO", "DWELLERS", "PLAYERS", "POI"};
        for (int index = 0; index < 8; ++index) {
            const auto random_uuid = QStringLiteral("00000000-0000-4000-8000-%1%2")
                                         .arg(random(), 8, 16, QLatin1Char('0'))
                                         .arg(index, 4, 16, QLatin1Char('0'));
            const auto random_dimension = dimensions[random() % dimensions.size()];
            const auto type = types[random() % types.size()];
            const auto key = testsupport::makeVillageKey(random_uuid.toStdString(), type, random_dimension);
            bl::nbt::compound_tag record("");
            record.put(new bl::nbt::int_tag("Marker", static_cast<int>(random() & 0xffff)));
            retained.emplace(key, record.serialize());
        }
        for (const auto& [key, value] : retained) QVERIFY(world.putRaw(key, value));
        QVERIFY(world.close());
        {
            WorldSession session(world.path(), QStringLiteral("Villages"), *context_);
            session.open();
            QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
            QVERIFY(!session.failed());
            QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));
            auto* section = findNbtSection(session.globalData(), QStringLiteral("Villages"));
            QVERIFY(section);
            QCOMPARE(section->count(), static_cast<int>(retained.size() + 1));
            const bool separate_dimension = dimension == QStringLiteral("Nether") || dimension == QStringLiteral("TheEnd");
            QCOMPARE(session.globalData()->villageRects().size(), separate_dimension ? std::size_t{2} : std::size_t{1});
            const auto label = dimension.isEmpty() ? VILLAGE_UUID : dimension + QLatin1Char('_') + VILLAGE_UUID;
            const auto selected = section->document()->itemLabels().indexOf(label + QStringLiteral(" / INFO"));
            QVERIFY(selected >= 0);
            QVERIFY(section->document()->removeItems({static_cast<int>(selected)}));
            QString error;
            QVERIFY2(commitSession(session, &error), qPrintable(error));
            session.close();
        }
        WorldSession reopened(world.path(), QStringLiteral("Villages"), *context_);
        reopened.open();
        QVERIFY(waitUntil([&] { return reopened.ready() || reopened.failed(); }));
        QVERIFY(!reopened.failed());
        QVERIFY(waitUntil([&] { return reopened.globalData()->loaded(); }));
        auto* section = findNbtSection(reopened.globalData(), QStringLiteral("Villages"));
        QVERIFY(section);
        std::string value;
        QVERIFY(!reopened.loader()->level().load_raw(raw_key, value));
        for (const auto& [key, expected] : retained) {
            QVERIFY2(reopened.loader()->level().load_raw(key, value), key.c_str());
            QCOMPARE(value, expected);
        }
        QCOMPARE(section->count(), static_cast<int>(retained.size()));
        QCOMPARE(reopened.globalData()->villageRects().size(), dimension.isEmpty() ? std::size_t{0} : std::size_t{1});
        reopened.close();
    }

    void portals_fixedKey() {
        TestWorld world;
        QVERIFY(populateGlobalData(world));
        QVERIFY(world.close());
        WorldSession session(world.path(), QStringLiteral("Portals"), *context_);
        session.open();
        QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
        QVERIFY(!session.failed());
        QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));

        auto* portals = findNbtSection(session.globalData(), QStringLiteral("Portals"));
        QVERIFY(portals);
        QVERIFY(portals->document()->singleRecord());
        QVERIFY(portals->document()->removeItem(0));
        const auto changes = session.globalData()->collectLevelDbChanges();
        QVERIFY(changes.contains("portals"));
        QVERIFY(changes.at("portals").empty());
        session.close();
    }

    void collectChanges_batch() {
        TestWorld world;
        QVERIFY(populateGlobalData(world));
        QVERIFY(world.close());
        WorldSession session(world.path(), QStringLiteral("Batch"), *context_);
        session.open();
        QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
        QVERIFY(!session.failed());
        QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));

        QVERIFY(removeFirstRecord(session.globalData(), QStringLiteral("Other")));
        QVERIFY(removeFirstRecord(session.globalData(), QStringLiteral("Players")));
        QVERIFY(removeFirstRecord(session.globalData(), QStringLiteral("Maps")));
        QString error;
        const auto changes = session.globalData()->collectLevelDbChanges(&error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(changes.contains("AutonomousEntities"));
        QVERIFY(changes.contains(PLAYER_KEY.toStdString()));
        QVERIFY(changes.contains("map_1"));
        session.close();
    }

    void collectChanges_error() {
        TestWorld world;
        QVERIFY(populateGlobalData(world));
        QVERIFY(world.close());
        WorldSession session(world.path(), QStringLiteral("Error"), *context_);
        session.open();
        QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
        QVERIFY(!session.failed());
        QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));

        auto* other = findNbtSection(session.globalData(), QStringLiteral("Other"));
        QVERIFY(other);
        QVERIFY(other->document()->addItem() >= 0);
        QString error;
        const auto changes = session.globalData()->collectLevelDbChanges(&error);
        QVERIFY(changes.empty());
        QVERIFY(!error.isEmpty());
        QVERIFY(error.contains(QStringLiteral("Other")));
        session.close();
    }

    void markPersisted_clearsDirty() {
        TestWorld world;
        QVERIFY(populateGlobalData(world));
        QVERIFY(world.close());
        WorldSession session(world.path(), QStringLiteral("Persist"), *context_);
        session.open();
        QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
        QVERIFY(!session.failed());
        QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));

        QVERIFY(removeFirstRecord(session.globalData(), QStringLiteral("Other")));
        QVERIFY(removeFirstRecord(session.globalData(), QStringLiteral("Maps")));
        QVERIFY(session.globalData()->isDirty());
        QString error;
        const auto changes = session.globalData()->collectLevelDbChanges(&error);
        QVERIFY(error.isEmpty());
        QCOMPARE(changes.size(), std::size_t{2});
        session.globalData()->markSaved();
        QVERIFY(!session.globalData()->isDirty());
        session.close();
    }

    void reload_discardsChanges() {
        TestWorld world;
        QVERIFY(populateGlobalData(world));
        QVERIFY(world.close());
        {
            WorldSession session(world.path(), QStringLiteral("Reload"), *context_);
            session.open();
            QVERIFY(waitUntil([&] { return session.ready() || session.failed(); }));
            QVERIFY(!session.failed());
            QVERIFY(waitUntil([&] { return session.globalData()->loaded(); }));
            QVERIFY(removeFirstRecord(session.globalData(), QStringLiteral("Other")));
            QVERIFY(session.globalData()->isDirty());
            session.close();
        }
        WorldSession reopened(world.path(), QStringLiteral("Reload"), *context_);
        reopened.open();
        QVERIFY(waitUntil([&] { return reopened.ready() || reopened.failed(); }));
        QVERIFY(!reopened.failed());
        QVERIFY(waitUntil([&] { return reopened.globalData()->loaded(); }));
        QCOMPARE(findSection(reopened.globalData(), QStringLiteral("Other"))->count(), 1);
        reopened.close();
    }

   private:
    std::unique_ptr<AppContext> context_;
};

QTEST_MAIN(TstGlobalData)
#include "tst_globaldata.moc"

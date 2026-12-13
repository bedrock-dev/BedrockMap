// Workspace session ownership, activation and close behavior.

#include <QtTest>

#include "base/appcontext.h"
#include "controller/sessioncontroller.h"
#include "support/testsupport.h"
#include "support/testworld.h"

namespace {
    constexpr int kOpenTimeoutMs = 60000;

    GlobalDataSection* findSection(GlobalDataController* data, const QString& title) {
        for (const QVariant& value : data->sections()) {
            auto* object = qvariant_cast<QObject*>(value);
            auto* section = qobject_cast<GlobalDataSection*>(object);
            if (section && section->title() == title) return section;
        }
        return nullptr;
    }

    bool makeDirty(WorldSession* session) {
        if (!session) return false;
        auto* other = dynamic_cast<GlobalNbtSection*>(findSection(session->globalData(), QStringLiteral("Other")));
        return other && other->count() == 1 && other->document()->removeItem(0);
    }
}  // namespace

class TstSessions : public QObject {
    Q_OBJECT

   private slots:
    void initTestCase() { context_ = std::make_unique<AppContext>(); }
    void cleanupTestCase() { context_.reset(); }

    void openWorld_reusesExisting() {
        TestWorld world;
        QVERIFY2(world.valid(), qPrintable(world.lastError()));
        QVERIFY(world.close());

        SessionController controller(*context_);
        auto* first = controller.openWorld(world.path(), QStringLiteral("First"));
        QVERIFY(first);
        auto* second = controller.openWorld(world.path(), QStringLiteral("Second"));
        QCOMPARE(second, first);
        QCOMPARE(controller.sessions()->count(), 1);

        auto* session = qobject_cast<WorldSession*>(first);
        QVERIFY(session);
        QTRY_VERIFY_WITH_TIMEOUT(session->ready() || session->failed(), kOpenTimeoutMs);
        QVERIFY(!session->failed());
    }

    void activeSession_followsIndex() {
        TestWorld first_world;
        TestWorld second_world;
        QVERIFY(first_world.close());
        QVERIFY(second_world.close());

        SessionController controller(*context_);
        auto* first = controller.openWorld(first_world.path(), QStringLiteral("First"));
        auto* second = controller.openWorld(second_world.path(), QStringLiteral("Second"));
        QVERIFY(first);
        QVERIFY(second);
        QCOMPARE(controller.sessions()->count(), 2);
        QCOMPARE(controller.activeIndex(), 1);
        QCOMPARE(controller.activeSession(), second);

        controller.setActiveIndex(0);
        QCOMPARE(controller.activeIndex(), 0);
        QCOMPARE(controller.activeSession(), first);
    }

    void close_removesCleanSession() {
        TestWorld first_world;
        TestWorld second_world;
        QVERIFY(first_world.close());
        QVERIFY(second_world.close());

        SessionController controller(*context_);
        auto* first = controller.openWorld(first_world.path(), QStringLiteral("First"));
        auto* second = controller.openWorld(second_world.path(), QStringLiteral("Second"));
        auto* first_session = qobject_cast<WorldSession*>(first);
        auto* second_session = qobject_cast<WorldSession*>(second);
        QVERIFY(first_session);
        QVERIFY(second_session);
        QTRY_VERIFY_WITH_TIMEOUT(first_session->ready() || first_session->failed(), kOpenTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(second_session->ready() || second_session->failed(), kOpenTimeoutMs);
        QVERIFY(!first_session->failed());
        QVERIFY(!second_session->failed());

        controller.setActiveIndex(1);
        controller.closeSession(0);
        QCOMPARE(controller.sessions()->count(), 1);
        QCOMPARE(controller.activeSession(), second);
    }

    void firstDirtySessionIndex() {
        TestWorld dirty_world;
        bl::nbt::compound_tag root("AutonomousEntities");
        root.put(new bl::nbt::int_tag("EntityCount", 1));
        QVERIFY(dirty_world.putNbt("AutonomousEntities", root));
        QVERIFY(dirty_world.close());
        TestWorld clean_world;
        QVERIFY(clean_world.close());

        SessionController controller(*context_);
        auto* dirty = qobject_cast<WorldSession*>(controller.openWorld(dirty_world.path(), QStringLiteral("Dirty")));
        auto* clean = qobject_cast<WorldSession*>(controller.openWorld(clean_world.path(), QStringLiteral("Clean")));
        QVERIFY(dirty);
        QVERIFY(clean);
        QTRY_VERIFY_WITH_TIMEOUT(dirty->globalData()->loaded(), kOpenTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(clean->globalData()->loaded(), kOpenTimeoutMs);
        QVERIFY(makeDirty(dirty));
        QTRY_VERIFY(dirty->isDirty());
        QVERIFY(!clean->isDirty());
        QCOMPARE(controller.firstDirtyIndex(), 0);
        QCOMPARE(controller.firstDirtySession(), dirty);
    }

    void discardSession() {
        TestWorld world;
        bl::nbt::compound_tag root("AutonomousEntities");
        root.put(new bl::nbt::int_tag("EntityCount", 1));
        QVERIFY(world.putNbt("AutonomousEntities", root));
        QVERIFY(world.close());

        {
            SessionController controller(*context_);
            auto* session = qobject_cast<WorldSession*>(controller.openWorld(world.path(), QStringLiteral("Discard")));
            QVERIFY(session);
            QTRY_VERIFY_WITH_TIMEOUT(session->globalData()->loaded(), kOpenTimeoutMs);
            QVERIFY(makeDirty(session));
            QTRY_VERIFY(session->isDirty());
            controller.discardSession(session);
            QCOMPARE(controller.sessions()->count(), 0);
        }

        WorldSession reopened(world.path(), QStringLiteral("Reopened"), *context_);
        reopened.open();
        QTRY_VERIFY_WITH_TIMEOUT(reopened.ready() || reopened.failed(), kOpenTimeoutMs);
        QVERIFY2(!reopened.failed(), qPrintable(reopened.errorMessage()));
        QTRY_VERIFY_WITH_TIMEOUT(reopened.globalData()->loaded(), kOpenTimeoutMs);
        GlobalDataSection* other = findSection(reopened.globalData(), QStringLiteral("Other"));
        QVERIFY(other);
        QCOMPARE(other->count(), 1);
        reopened.close();
    }

   private:
    std::unique_ptr<AppContext> context_;
};

QTEST_MAIN(TstSessions)
#include "tst_sessions.moc"

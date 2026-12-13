// NbtDocumentController loading, editing, export and LevelDB planning.

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>
#include <memory>
#include <string>

#include "controller/nbtdocumentcontroller.h"
#include "nbt.h"
#include "support/testsupport.h"

namespace {
    NbtRootList makeRoots(std::initializer_list<int> values) {
        NbtRootList roots;
        int index = 0;
        for (const int value : values) {
            auto root = std::make_unique<bl::nbt::compound_tag>("root" + std::to_string(index++));
            root->put(new bl::nbt::int_tag("Value", value));
            roots.push_back(std::move(root));
        }
        return roots;
    }

    QByteArray serialized(const NbtRootList& roots) {
        QByteArray result;
        for (const auto& root : roots) {
            const std::string data = root->serialize();
            result.append(data.data(), static_cast<qsizetype>(data.size()));
        }
        return result;
    }

    QUrl writeFile(const QTemporaryDir& directory, const QString& name, const QByteArray& data) {
        const QString path = directory.filePath(name);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return {};
        if (file.write(data) != data.size()) return {};
        return QUrl::fromLocalFile(path);
    }

    int itemValue(const NbtDocumentController& document, int index) {
        auto root = document.itemCopy(index);
        if (!root) return -1;
        const auto* value = root->get("Value");
        const auto* integer = value ? value->as<const bl::nbt::int_tag*>() : nullptr;
        return integer ? integer->value : -1;
    }
}  // namespace

class TstNbtDocument : public QObject {
    Q_OBJECT

   private slots:
    void loadFile_singleRoot() {
        QTemporaryDir directory;
        auto roots = makeRoots({42});
        const QUrl url = writeFile(directory, QStringLiteral("single.nbt"), serialized(roots));
        QVERIFY(!url.isEmpty());

        NbtDocumentController document;
        QVERIFY(document.loadFile(url));
        QVERIFY(document.hasDocument());
        QVERIFY(document.fileBacked());
        QCOMPARE(document.rootCount(), 1);
        QCOMPARE(document.currentIndex(), 0);
        QCOMPARE(itemValue(document, 0), 42);
        QVERIFY(!document.dirty());
        QVERIFY(document.lastError().isEmpty());
    }

    void loadFile_recordStack() {
        QTemporaryDir directory;
        auto roots = makeRoots({1, 2});
        const QUrl url = writeFile(directory, QStringLiteral("records.nbts"), serialized(roots));
        QVERIFY(!url.isEmpty());

        NbtDocumentController document;
        QVERIFY(document.loadFile(url));
        QCOMPARE(document.rootCount(), 2);
        QCOMPARE(itemValue(document, 0), 1);
        QCOMPARE(itemValue(document, 1), 2);
        QCOMPARE(document.itemLabels(), QStringList({QStringLiteral("0"), QStringLiteral("1")}));
    }

    void loadFile_invalid() {
        QTemporaryDir directory;
        const QUrl url = writeFile(directory, QStringLiteral("broken.nbt"), QByteArray("not nbt"));
        QVERIFY(!url.isEmpty());

        NbtDocumentController document;
        QVERIFY(!document.loadFile(url));
        QVERIFY(!document.hasDocument());
        QCOMPARE(document.rootCount(), 0);
        QVERIFY(!document.lastError().isEmpty());
    }

    void save_roundTrip() {
        QTemporaryDir directory;
        auto roots = makeRoots({7});
        const QUrl source = writeFile(directory, QStringLiteral("source.nbt"), serialized(roots));
        NbtDocumentController document;
        QVERIFY(document.loadFile(source));

        const QUrl destination = QUrl::fromLocalFile(directory.filePath(QStringLiteral("saved.nbt")));
        QVERIFY(document.saveAs(destination));
        QVERIFY(!document.dirty());

        NbtDocumentController reloaded;
        QVERIFY(reloaded.loadFile(destination));
        QCOMPARE(reloaded.rootCount(), 1);
        QCOMPARE(itemValue(reloaded, 0), 7);
    }

    void saveAs_changesTarget() {
        QTemporaryDir directory;
        auto roots = makeRoots({8});
        const QUrl source = writeFile(directory, QStringLiteral("source.nbt"), serialized(roots));
        NbtDocumentController document;
        QVERIFY(document.loadFile(source));

        const QUrl destination = QUrl::fromLocalFile(directory.filePath(QStringLiteral("renamed.nbt")));
        QVERIFY(document.saveAs(destination));
        QCOMPARE(QFileInfo(document.filePath()).fileName(), QStringLiteral("renamed.nbt"));
        QCOMPARE(document.documentTitle(), QStringLiteral("renamed.nbt"));
    }

    void importFile_appendsRecords() {
        QTemporaryDir directory;
        auto first_roots = makeRoots({10});
        auto second_roots = makeRoots({20});
        const QUrl first = writeFile(directory, QStringLiteral("first.nbt"), serialized(first_roots));
        const QUrl second = writeFile(directory, QStringLiteral("second.nbt"), serialized(second_roots));

        NbtDocumentController document;
        QVERIFY(document.loadFile(first));
        QVERIFY(document.importFile(second));
        QCOMPARE(document.rootCount(), 2);
        QCOMPARE(document.currentIndex(), 1);
        QCOMPARE(itemValue(document, 1), 20);
        QVERIFY(document.dirty());
    }

    void replaceFile_replacesCurrent() {
        QTemporaryDir directory;
        auto first_roots = makeRoots({1});
        auto replacement_roots = makeRoots({99});
        const QUrl first = writeFile(directory, QStringLiteral("first.nbt"), serialized(first_roots));
        const QUrl replacement = writeFile(directory, QStringLiteral("replacement.nbt"), serialized(replacement_roots));

        NbtDocumentController document;
        document.setSingleRecord(true);
        QVERIFY(document.loadFile(first));
        QVERIFY(document.replaceFile(replacement));
        QCOMPARE(document.rootCount(), 1);
        QCOMPARE(itemValue(document, 0), 99);
        QVERIFY(document.dirty());
    }

    void exportItems_selection() {
        QTemporaryDir directory;
        auto roots = makeRoots({3, 4, 5});
        const QUrl source = writeFile(directory, QStringLiteral("records.nbts"), serialized(roots));
        NbtDocumentController document;
        QVERIFY(document.loadFile(source));

        const QUrl destination = QUrl::fromLocalFile(directory.filePath(QStringLiteral("selection.nbts")));
        QVERIFY(document.exportItems(QList<int>{2, 0, 2}, destination));
        NbtDocumentController exported;
        QVERIFY(exported.loadFile(destination));
        QCOMPARE(exported.rootCount(), 2);
        QCOMPARE(itemValue(exported, 0), 3);
        QCOMPARE(itemValue(exported, 1), 5);
        QVERIFY(!document.exportItems({}, destination));
    }

    void addRemoveClear() {
        NbtDocumentController document;
        document.createNew();
        QVERIFY(document.hasDocument());
        QCOMPARE(document.rootCount(), 0);
        QVERIFY(document.dirty());

        QCOMPARE(document.addItem(), 0);
        QCOMPARE(document.addItem(), 1);
        QCOMPARE(document.rootCount(), 2);
        QCOMPARE(document.currentIndex(), 1);
        QVERIFY(document.removeItem(0));
        QCOMPARE(document.rootCount(), 1);
        QCOMPARE(document.currentIndex(), 0);
        QVERIFY(document.clearContents());
        QCOMPARE(document.rootCount(), 0);
        QCOMPARE(document.currentIndex(), -1);
        QVERIFY(document.dirty());
    }

    void dirty_tracking() {
        NbtDocumentController document;
        auto roots = makeRoots({1});
        document.loadMemory(std::move(roots), {QStringLiteral("key")});
        QVERIFY(!document.dirty());
        QVERIFY(document.addItem() >= 0);
        QVERIFY(document.dirty());
        document.markPersisted();
        QVERIFY(!document.dirty());
    }

    void readOnly_rejectsEdits() {
        NbtDocumentController document;
        auto roots = makeRoots({1});
        document.loadMemory(std::move(roots), {QStringLiteral("key")});
        document.setReadOnly(true);

        QCOMPARE(document.addItem(), -1);
        QVERIFY(!document.removeItem(0));
        QVERIFY(!document.clearContents());
        QVERIFY(!document.saveAs(QUrl::fromLocalFile(QStringLiteral("readonly.nbt"))));
    }

    void singleRecord_mode() {
        QTemporaryDir directory;
        auto first_roots = makeRoots({1});
        auto second_roots = makeRoots({2});
        const QUrl first = writeFile(directory, QStringLiteral("first.nbt"), serialized(first_roots));
        const QUrl second = writeFile(directory, QStringLiteral("second.nbt"), serialized(second_roots));

        NbtDocumentController document;
        document.setSingleRecord(true);
        QVERIFY(document.loadFile(first));
        QCOMPARE(document.rootCount(), 1);
        QCOMPARE(document.addItem(), -1);
        QVERIFY(!document.importFile(second));
    }

    void levelDbPlan_changes() {
        NbtDocumentController document;
        auto roots = makeRoots({1, 2});
        document.loadMemory(std::move(roots), {QStringLiteral("global/a"), QStringLiteral("global/b")});
        document.setKeyResolver([](bl::nbt::compound_tag*, int, const QString&) { return QStringLiteral("global/new"); });
        document.selectItem(1);
        QVERIFY(document.treeModel()->updateNode(1, QStringLiteral("Value"), QStringLiteral("20")));
        QVERIFY(document.removeItem(0));
        QVERIFY(document.addItem() >= 0);

        const NbtLevelDbPlan plan = document.prepareLevelDbChanges();
        QVERIFY(plan.prepared);
        QVERIFY(plan.error.isEmpty());
        QVERIFY(plan.changes.contains("global/a"));
        QVERIFY(plan.changes.at("global/a").empty());
        QVERIFY(plan.changes.contains("global/b"));
        QVERIFY(plan.changes.contains("global/new"));
    }

    void levelDbPlan_keyResolver() {
        NbtDocumentController document;
        auto roots = makeRoots({1});
        document.loadMemory(std::move(roots), {QStringLiteral("global/existing")});
        document.setKeyResolver([](bl::nbt::compound_tag*, int, const QString& existing) {
            return existing.isEmpty() ? QStringLiteral("global/generated") : existing;
        });
        QVERIFY(document.addItem() >= 0);
        NbtLevelDbPlan plan = document.prepareLevelDbChanges();
        QVERIFY(plan.error.isEmpty());
        QVERIFY(plan.changes.contains("global/generated"));
        document.markPersisted(plan);
        QVERIFY(!document.dirty());

        document.setKeyResolver([](bl::nbt::compound_tag*, int, const QString&) { return QStringLiteral("global/existing"); });
        QVERIFY(document.addItem() >= 0);
        plan = document.prepareLevelDbChanges();
        QVERIFY(!plan.error.isEmpty());
        QVERIFY(!document.lastError().isEmpty());
    }
};

QTEST_MAIN(TstNbtDocument)
#include "tst_nbtdocument.moc"

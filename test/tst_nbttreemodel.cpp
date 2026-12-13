// NbtTreeModel expansion, editing, structural changes and clipboard operations.

#include <QAbstractItemModelTester>
#include <QtTest>
#include <memory>

#include "base/binaryclipboard.h"
#include "model/nbttreemodel.h"
#include "nbt.h"
#include "support/testsupport.h"

namespace {
    std::unique_ptr<bl::nbt::compound_tag> makeRoot() {
        auto root = std::make_unique<bl::nbt::compound_tag>("root");
        root->put(new bl::nbt::byte_tag("byte", 1));
        root->put(new bl::nbt::short_tag("short", 2));
        root->put(new bl::nbt::int_tag("alpha", 3));
        root->put(new bl::nbt::long_tag("long", 4));
        root->put(new bl::nbt::float_tag("float", 1.5f));
        root->put(new bl::nbt::double_tag("double", 2.5));
        root->put(new bl::nbt::string_tag("text", "hello"));

        auto* nested = new bl::nbt::compound_tag("nested");
        nested->put(new bl::nbt::string_tag("name", "child"));
        root->put(nested);

        auto* list = new bl::nbt::list_tag("items");
        list->push_back(new bl::nbt::int_tag("", 10));
        root->put(list);
        return root;
    }

    int rowForKey(const NbtTreeModel& model, const QString& key) {
        for (int row = 0; row < model.count(); ++row) {
            if (model.data(model.index(row), NbtTreeModel::KeyRole).toString() == key) return row;
        }
        return -1;
    }
}  // namespace

class TstNbtTreeModel : public QObject {
    Q_OBJECT

   private slots:
    void modelTester() {
        auto root = makeRoot();
        NbtTreeModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setRoot(root.get());
        QCOMPARE(model.count(), 10);
        QCOMPARE(model.roleNames().value(NbtTreeModel::KeyRole), QByteArray("key"));
        QCOMPARE(model.roleNames().value(NbtTreeModel::ValueRole), QByteArray("value"));
    }

    void expandCollapse() {
        auto root = makeRoot();
        NbtTreeModel model;
        model.setRoot(root.get());
        const int collapsed_count = model.count();

        model.expandAll();
        QVERIFY(model.count() > collapsed_count);
        QVERIFY(model.data(model.index(rowForKey(model, QStringLiteral("nested"))), NbtTreeModel::ExpandedRole).toBool());

        model.collapseAll();
        QCOMPARE(model.count(), collapsed_count);
        QVERIFY(model.data(model.index(0), NbtTreeModel::ExpandedRole).toBool());

        const int nested_row = rowForKey(model, QStringLiteral("nested"));
        QVERIFY(model.toggleExpanded(nested_row));
        QVERIFY(model.count() > collapsed_count);
        QCOMPARE(model.data(model.index(rowForKey(model, QStringLiteral("nested"))), NbtTreeModel::ExpandedRole).toBool(), true);
    }

    void updateNode_valueTypes() {
        auto root = makeRoot();
        NbtTreeModel model;
        model.setRoot(root.get());

        QVERIFY(model.updateNode(rowForKey(model, QStringLiteral("byte")), QStringLiteral("byte"), QStringLiteral("127")));
        QVERIFY(!model.updateNode(rowForKey(model, QStringLiteral("byte")), QStringLiteral("byte"), QStringLiteral("128")));
        QVERIFY(model.updateNode(rowForKey(model, QStringLiteral("short")), QStringLiteral("short"), QStringLiteral("-32768")));
        QVERIFY(!model.updateNode(rowForKey(model, QStringLiteral("short")), QStringLiteral("short"), QStringLiteral("40000")));
        QVERIFY(model.updateNode(rowForKey(model, QStringLiteral("alpha")), QStringLiteral("alpha"), QStringLiteral("42")));
        QVERIFY(model.updateNode(rowForKey(model, QStringLiteral("float")), QStringLiteral("float"), QStringLiteral("3.25")));
        QVERIFY(!model.updateNode(rowForKey(model, QStringLiteral("float")), QStringLiteral("float"), QStringLiteral("bad")));
        QVERIFY(model.updateNode(rowForKey(model, QStringLiteral("text")), QStringLiteral("text"), QStringLiteral("changed")));

        QCOMPARE(model.data(model.index(rowForKey(model, QStringLiteral("alpha"))), NbtTreeModel::ValueRole).toString(),
                 QStringLiteral("42"));
        QCOMPARE(model.data(model.index(rowForKey(model, QStringLiteral("text"))), NbtTreeModel::ValueRole).toString(),
                 QStringLiteral("changed"));
    }

    void updateNode_rename() {
        auto root = makeRoot();
        NbtTreeModel model;
        model.setRoot(root.get());
        QVERIFY(model.updateNode(rowForKey(model, QStringLiteral("alpha")), QStringLiteral("renamed"), QStringLiteral("9")));
        QCOMPARE(rowForKey(model, QStringLiteral("alpha")), -1);
        QVERIFY(rowForKey(model, QStringLiteral("renamed")) >= 0);
        QVERIFY(!model.updateNode(rowForKey(model, QStringLiteral("renamed")), QStringLiteral("text"), QStringLiteral("1")));
        QVERIFY(!model.lastError().isEmpty());
    }

    void addChild_types() {
        auto root = makeRoot();
        NbtTreeModel model;
        model.setRoot(root.get());

        QVERIFY(model.addChild(0, static_cast<int>(bl::nbt::Int), QStringLiteral("added"), QStringLiteral("5")));
        QVERIFY(rowForKey(model, QStringLiteral("added")) >= 0);
        QVERIFY(!model.addChild(0, static_cast<int>(bl::nbt::Int), QStringLiteral("added"), QStringLiteral("6")));

        const int list_row = rowForKey(model, QStringLiteral("items"));
        QVERIFY(model.addChild(list_row, static_cast<int>(bl::nbt::Int), QString(), QStringLiteral("11")));
        QVERIFY(!model.addChild(list_row, static_cast<int>(bl::nbt::String), QString(), QStringLiteral("wrong")));
        QCOMPARE(model.childTypeForRow(list_row), static_cast<int>(bl::nbt::Int));
    }

    void removeNode_clearChildren() {
        auto root = makeRoot();
        NbtTreeModel model;
        model.setRoot(root.get());

        QVERIFY(model.removeNode(rowForKey(model, QStringLiteral("alpha"))));
        QCOMPARE(rowForKey(model, QStringLiteral("alpha")), -1);

        const int nested_row = rowForKey(model, QStringLiteral("nested"));
        QVERIFY(model.clearChildren(nested_row));
        QVERIFY(!model.data(model.index(nested_row), NbtTreeModel::CanClearRole).toBool());
        const auto* nested = root->get("nested");
        QVERIFY(nested);
        QVERIFY(static_cast<const bl::nbt::compound_tag*>(nested)->value.empty());
    }

    void copyPaste() {
        auto root = makeRoot();
        NbtTreeModel model;
        auto clipboard = BinaryClipboard::create();
        QVERIFY(clipboard);
        model.setClipboard(clipboard.get());
        model.setRoot(root.get());

        QVERIFY(model.copyNode(rowForKey(model, QStringLiteral("alpha"))));
        const int nested_row = rowForKey(model, QStringLiteral("nested"));
        QVERIFY(model.pasteInto(nested_row));
        const auto* nested = static_cast<const bl::nbt::compound_tag*>(root->get("nested"));
        QVERIFY(nested);
        const auto* pasted = nested->get("alpha");
        QVERIFY(pasted);
        QCOMPARE(pasted->as<const bl::nbt::int_tag*>()->value, 3);
    }
};

QTEST_MAIN(TstNbtTreeModel)
#include "tst_nbttreemodel.moc"

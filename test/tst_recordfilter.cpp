// Record filtering over in-memory entries, generic list models and NBT documents.

#include <QAbstractListModel>
#include <QtTest>
#include <memory>
#include <vector>

#include "controller/nbtdocumentcontroller.h"
#include "controller/nbtrecordfiltermodel.h"
#include "controller/recordfiltermodel.h"
#include "nbt.h"
#include "support/testsupport.h"

namespace {
    class TestFilterModel final : public RecordFilterModel {
       public:
        using RecordFilterModel::RecordFilterModel;

        void setLabels(const QStringList& labels) {
            QVector<SourceEntry> entries;
            entries.reserve(labels.size());
            for (const QString& label : labels) entries.push_back(makeEntry(label, QStringLiteral("icon:") + label));
            setSourceEntries(std::move(entries));
        }

        void setCurrent(int index) { setCurrentSourceIndex(index); }
    };

    class TestListSource final : public QAbstractListModel {
       public:
        enum Role { LabelRole = Qt::UserRole + 1, IconRole };

        explicit TestListSource(QObject* parent = nullptr) : QAbstractListModel(parent) {}

        int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : records_.size(); }

        QVariant data(const QModelIndex& index, int role) const override {
            if (!index.isValid() || index.row() < 0 || index.row() >= records_.size()) return {};
            const auto& record = records_.at(index.row());
            if (role == Qt::DisplayRole || role == LabelRole) return record.first;
            if (role == IconRole) return record.second;
            return {};
        }

        QHash<int, QByteArray> roleNames() const override { return {{LabelRole, "label"}, {IconRole, "itemIcon"}}; }

        void append(QString label, QString icon) {
            const int row = records_.size();
            beginInsertRows({}, row, row);
            records_.append({std::move(label), std::move(icon)});
            endInsertRows();
        }

        void removeAt(int row) {
            if (row < 0 || row >= records_.size()) return;
            beginRemoveRows({}, row, row);
            records_.removeAt(row);
            endRemoveRows();
        }

        void setLabel(int row, const QString& label) {
            if (row < 0 || row >= records_.size()) return;
            records_[row].first = label;
            emit dataChanged(index(row), index(row), {LabelRole, Qt::DisplayRole});
        }

       private:
        QVector<QPair<QString, QString>> records_;
    };

    NbtRootList makeRoots(int count) {
        NbtRootList roots;
        for (int index = 0; index < count; ++index) {
            auto root = std::make_unique<bl::nbt::compound_tag>("root" + std::to_string(index));
            root->put(new bl::nbt::int_tag("Index", index));
            roots.push_back(std::move(root));
        }
        return roots;
    }

    NbtItemPresenter labelsPresenter() {
        return [](const bl::nbt::compound_tag*, int index, const QString&) {
            static const QStringList labels{QStringLiteral("Alpha"), QStringLiteral("Beta"), QStringLiteral("Gamma")};
            return NbtItemPresentation{index < labels.size() ? labels.at(index) : QStringLiteral("Item %1").arg(index),
                                       QStringLiteral("icon:%1").arg(index)};
        };
    }
}

class TstRecordFilter : public QObject {
    Q_OBJECT

   private slots:
    void plainText_caseFolded() {
        TestFilterModel model;
        model.setLabels({QStringLiteral("Sword"), QStringLiteral("APPLE"), QStringLiteral("Pickaxe")});
        model.setFilterText(QStringLiteral("sw"));
        model.flushFilter();
        QCOMPARE(model.count(), 1);
        QCOMPARE(model.data(model.index(0), RecordFilterModel::LabelRole).toString(), QStringLiteral("Sword"));

        model.setFilterText(QStringLiteral("app"));
        model.flushFilter();
        QCOMPARE(model.count(), 1);
        QCOMPARE(model.data(model.index(0), RecordFilterModel::LabelRole).toString(), QStringLiteral("APPLE"));
    }

    void regex_caseInsensitive() {
        TestFilterModel model;
        model.setLabels({QStringLiteral("Sword"), QStringLiteral("APPLE"), QStringLiteral("Pickaxe")});
        model.setFilterRegex(true);
        model.setFilterText(QStringLiteral("^(sw|app)"));
        model.flushFilter();
        QCOMPARE(model.count(), 2);
        QCOMPARE(model.sourceIndexAt(0), 0);
        QCOMPARE(model.sourceIndexAt(1), 1);
    }

    void regex_invalid() {
        TestFilterModel model;
        model.setLabels({QStringLiteral("Alpha"), QStringLiteral("Beta")});
        model.setFilterRegex(true);
        model.setFilterText(QStringLiteral("["));
        model.flushFilter();
        QCOMPARE(model.count(), 0);
    }

    void debounce_flush() {
        TestFilterModel model;
        model.setLabels({QStringLiteral("APPLE"), QStringLiteral("Banana"), QStringLiteral("Pickaxe")});
        model.setFilterText(QStringLiteral("app"));
        QCOMPARE(model.count(), 3);
        model.setFilterText(QStringLiteral("pick"));
        QCOMPARE(model.count(), 3);
        model.flushFilter();
        QCOMPARE(model.count(), 1);
        QCOMPARE(model.data(model.index(0), RecordFilterModel::LabelRole).toString(), QStringLiteral("Pickaxe"));
    }

    void currentIndex_mapping() {
        TestFilterModel model;
        model.setLabels({QStringLiteral("Alpha"), QStringLiteral("Beta"), QStringLiteral("Gamma")});
        model.setCurrent(2);
        QCOMPARE(model.currentIndex(), 2);
        QCOMPARE(model.currentIcon(), QStringLiteral("icon:Gamma"));

        model.setFilterText(QStringLiteral("alp"));
        model.flushFilter();
        QCOMPARE(model.currentIndex(), -1);
        QVERIFY(model.currentIcon().isEmpty());

        model.setFilterText(QStringLiteral("gam"));
        model.flushFilter();
        QCOMPARE(model.currentIndex(), 0);
        QCOMPARE(model.sourceIndexAt(model.currentIndex()), 2);
    }

    void dialogItems() {
        TestFilterModel model;
        model.setLabels({QStringLiteral("Alpha"), QStringLiteral("APPLE"), QStringLiteral("Pickaxe")});
        model.setFilterText(QStringLiteral("app"));
        model.flushFilter();
        const QVariantList items = model.dialogItems();
        QCOMPARE(items.size(), 1);
        const QVariantMap item = items.front().toMap();
        QCOMPARE(item.value(QStringLiteral("text")).toString(), QStringLiteral("APPLE"));
        QCOMPARE(item.value(QStringLiteral("value")).toInt(), 1);
    }

    void listSource_updates() {
        TestListSource source;
        source.append(QStringLiteral("Sword"), QStringLiteral("a"));
        source.append(QStringLiteral("APPLE"), QStringLiteral("b"));

        RecordListFilterModel model;
        model.setSourceModel(&source);
        QCOMPARE(model.count(), 2);

        source.append(QStringLiteral("Pickaxe"), QStringLiteral("c"));
        QCOMPARE(model.count(), 3);
        model.setFilterText(QStringLiteral("pick"));
        model.flushFilter();
        QCOMPARE(model.count(), 1);

        source.removeAt(0);
        QCOMPARE(model.count(), 1);
        source.setLabel(1, QStringLiteral("Axe"));
        QCOMPARE(model.count(), 0);
    }

    void nbtSource_followsDocument() {
        NbtDocumentController document;
        document.loadMemory(makeRoots(3), {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")},
                            QStringLiteral("Records"), labelsPresenter());
        NbtRecordFilterModel model;
        model.setDocument(&document);
        QCOMPARE(model.count(), 3);
        QCOMPARE(model.currentIndex(), 0);

        document.selectItem(1);
        QCOMPARE(model.currentIndex(), 1);
        model.setFilterText(QStringLiteral("alp"));
        model.flushFilter();
        QCOMPARE(model.count(), 1);
        QCOMPARE(model.currentIndex(), -1);

        document.selectItem(0);
        QCOMPARE(model.currentIndex(), 0);
        QVERIFY(document.addItem() >= 0);
        model.setFilterText({});
        model.flushFilter();
        QCOMPARE(model.count(), 4);
        QCOMPARE(model.currentIndex(), 3);
    }
};

QTEST_MAIN(TstRecordFilter)
#include "tst_recordfilter.moc"

// GlobalStructureSection raw records, exports and LevelDB changes.

#include <QAbstractItemModelTester>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "base/appcontext.h"
#include "controller/globalstructuresection.h"
#include "support/testsupport.h"

namespace {
    constexpr std::string_view PREFIX = "structuretemplate_mystructure:";

    QByteArray structureBytes(const QString& name = QStringLiteral("small_all.mcstructure")) {
        QFile file(testsupport::levelDataPath(QStringLiteral("mcstructures/") + name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

    QUrl copyStructure(const QTemporaryDir& directory, const QString& fileName) {
        const QString target = directory.filePath(fileName);
        return QFile::copy(testsupport::levelDataPath(QStringLiteral("mcstructures/small_all.mcstructure")), target)
                   ? QUrl::fromLocalFile(target)
                   : QUrl{};
    }

    std::string keyFor(const QString& label) { return std::string(PREFIX) + label.toStdString(); }

    std::vector<std::pair<std::string, QByteArray>> makeRecords(std::initializer_list<QString> labels) {
        std::vector<std::pair<std::string, QByteArray>> records;
        const QByteArray raw = structureBytes();
        for (const QString& label : labels) records.emplace_back(keyFor(label), raw);
        return records;
    }
}  // namespace

class TstGlobalStructure : public QObject {
    Q_OBJECT

   private slots:
    void initTestCase() { context_ = std::make_unique<AppContext>(); }
    void cleanupTestCase() { context_.reset(); }

    void load_rawRecords() {
        GlobalStructureSection section(makeRecords({QStringLiteral("castle"), QStringLiteral("house")}), *context_);
        QCOMPARE(section.count(), 2);
        QCOMPARE(section.currentIndex(), 0);
        QCOMPARE(section.currentLabel(), QStringLiteral("castle"));
        QCOMPARE(section.records()->recordAt(0)->label, QStringLiteral("castle"));
        QCOMPARE(section.records()->recordAt(1)->raw, structureBytes());
        QVERIFY(!section.isDirty());
    }

    void import_valid() {
        QTemporaryDir directory;
        GlobalStructureSection section({}, *context_);
        const QUrl source = copyStructure(directory, QStringLiteral("castle.mcstructure"));
        QVERIFY(!source.isEmpty());
        QVERIFY(section.importStructure(source));
        QCOMPARE(section.count(), 1);
        QCOMPARE(section.currentIndex(), 0);
        QCOMPARE(section.currentLabel(), QStringLiteral("castle"));
        QCOMPARE(section.records()->recordAt(0)->key, keyFor(QStringLiteral("castle")));
        QVERIFY(section.isDirty());
    }

    void import_invalid() {
        QTemporaryDir directory;
        GlobalStructureSection section(makeRecords({QStringLiteral("existing")}), *context_);
        const QString path = directory.filePath(QStringLiteral("broken.mcstructure"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("broken");
        file.close();

        QVERIFY(!section.importStructure(QUrl::fromLocalFile(path)));
        QCOMPARE(section.count(), 1);
        QVERIFY(!section.lastError().isEmpty());
        QVERIFY(!section.isDirty());
    }

    void import_uniqueKey() {
        QTemporaryDir directory;
        GlobalStructureSection section(makeRecords({QStringLiteral("castle")}), *context_);
        section.removeItems({0});
        QCOMPARE(section.count(), 0);

        const QUrl source = copyStructure(directory, QStringLiteral("castle.mcstructure"));
        QVERIFY(section.importStructure(source));
        QCOMPARE(section.count(), 1);
        QCOMPARE(section.records()->recordAt(0)->key, keyFor(QStringLiteral("castle_2")));
        QVERIFY(section.importStructure(source));
        QCOMPARE(section.records()->recordAt(1)->key, keyFor(QStringLiteral("castle_3")));
    }

    void replace_current() {
        QTemporaryDir directory;
        GlobalStructureSection section(makeRecords({QStringLiteral("castle")}), *context_);
        const std::string original_key = section.records()->recordAt(0)->key;
        const QString replacement_path = directory.filePath(QStringLiteral("replacement.mcstructure"));
        QVERIFY(QFile::copy(testsupport::levelDataPath(QStringLiteral("mcstructures/test2.mcstructure")), replacement_path));
        const QByteArray replacement = structureBytes(QStringLiteral("test2.mcstructure"));

        QVERIFY(section.replaceCurrentStructure(QUrl::fromLocalFile(replacement_path)));
        QCOMPARE(section.count(), 1);
        QCOMPARE(section.records()->recordAt(0)->key, original_key);
        QCOMPARE(section.records()->recordAt(0)->raw, replacement);
        QVERIFY(section.isDirty());
    }

    void export_current() {
        QTemporaryDir directory;
        GlobalStructureSection section(makeRecords({QStringLiteral("castle")}), *context_);
        const QUrl output = QUrl::fromLocalFile(directory.filePath(QStringLiteral("castle.mcstructure")));
        QVERIFY(section.exportCurrentStructure(output));
        QFile file(output.toLocalFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), section.records()->recordAt(0)->raw);
    }

    void export_multiple() {
        QTemporaryDir directory;
        GlobalStructureSection section(makeRecords({QStringLiteral("first"), QStringLiteral("second")}), *context_);
        const QUrl output = QUrl::fromLocalFile(directory.filePath(QStringLiteral("records.nbts")));
        QVERIFY(section.exportItems({1, 0}, output));
        QFile file(output.toLocalFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), section.records()->recordAt(1)->raw + section.records()->recordAt(0)->raw);
    }

    void remove_selection() {
        GlobalStructureSection section(makeRecords({QStringLiteral("first"), QStringLiteral("second"), QStringLiteral("third")}),
                                       *context_);
        section.selectItem(1);
        const std::string kept_key = section.records()->recordAt(1)->key;
        QVERIFY(section.removeItems({0}));
        QCOMPARE(section.count(), 2);
        QCOMPARE(section.records()->recordAt(section.currentIndex())->key, kept_key);

        QVERIFY(section.removeItems({section.currentIndex()}));
        QCOMPARE(section.count(), 1);
        QVERIFY(section.currentIndex() >= 0);
        QCOMPARE(section.records()->recordAt(section.currentIndex())->label, QStringLiteral("third"));
    }

    void collectChanges() {
        QTemporaryDir directory;
        GlobalStructureSection section(makeRecords({QStringLiteral("replace"), QStringLiteral("delete")}), *context_);
        const QString replacement_path = directory.filePath(QStringLiteral("new.mcstructure"));
        QVERIFY(QFile::copy(testsupport::levelDataPath(QStringLiteral("mcstructures/test2.mcstructure")), replacement_path));
        const QByteArray replacement = structureBytes(QStringLiteral("test2.mcstructure"));

        QVERIFY(section.replaceCurrentStructure(QUrl::fromLocalFile(replacement_path)));
        QVERIFY(section.removeItems({1}));
        QVERIFY(section.importStructure(QUrl::fromLocalFile(replacement_path)));

        std::unordered_map<std::string, std::string> changes;
        QString error;
        QVERIFY(section.collectLevelDbChanges(changes, error));
        QVERIFY(error.isEmpty());
        QCOMPARE(changes.size(), std::size_t{3});
        QVERIFY(changes.contains(keyFor(QStringLiteral("replace"))));
        QVERIFY(changes.at(keyFor(QStringLiteral("replace"))).size() == static_cast<size_t>(replacement.size()));
        QVERIFY(changes.contains(keyFor(QStringLiteral("delete"))));
        QVERIFY(changes.at(keyFor(QStringLiteral("delete"))).empty());
        QVERIFY(changes.contains(keyFor(QStringLiteral("new"))));
    }

    void markPersisted() {
        GlobalStructureSection section(makeRecords({QStringLiteral("first"), QStringLiteral("second")}), *context_);
        QVERIFY(section.removeItems({0}));
        QVERIFY(section.isDirty());
        section.markPersisted();
        QVERIFY(!section.isDirty());
        std::unordered_map<std::string, std::string> changes;
        QString error;
        QVERIFY(section.collectLevelDbChanges(changes, error));
        QVERIFY(changes.empty());
        QVERIFY(error.isEmpty());
    }

    void modelSignals() {
        QTemporaryDir directory;
        GlobalStructureSection section({}, *context_);
        QAbstractItemModelTester tester(section.records(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy count_changed(section.records(), &StructureRecordModel::countChanged);
        QSignalSpy dirty_changed(section.records(), &StructureRecordModel::dirtyChanged);
        const QUrl source = copyStructure(directory, QStringLiteral("signal.mcstructure"));
        QVERIFY(section.importStructure(source));
        QCOMPARE(count_changed.count(), 1);
        QVERIFY(dirty_changed.count() >= 1);
        QVERIFY(section.removeItems({0}));
        QCOMPARE(count_changed.count(), 2);
    }

   private:
    std::unique_ptr<AppContext> context_;
};

QTEST_MAIN(TstGlobalStructure)
#include "tst_globalstructure.moc"

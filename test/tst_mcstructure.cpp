// Mcstructure parsing, block-volume loading and exports.

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QVector3D>
#include <QtEndian>
#include <QtTest>
#include <functional>
#include <string>

#include "base/appcontext.h"
#include "controller/blockvolumecontroller.h"
#include "controller/mcstructurevolumesource.h"
#include "mcstructure.h"
#include "support/testsupport.h"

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

    QByteArray readFixture(const QString& name) {
        QFile file(testsupport::levelDataPath(QStringLiteral("mcstructures/") + name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

    QUrl fixtureUrl(const QString& name) { return QUrl::fromLocalFile(testsupport::levelDataPath(QStringLiteral("mcstructures/") + name)); }
}  // namespace

class TstMcstructure : public QObject {
    Q_OBJECT

   private slots:
    void initTestCase() { context_ = std::make_unique<AppContext>(); }
    void cleanupTestCase() { context_.reset(); }

    void validate_valid() {
        const QByteArray raw = readFixture(QStringLiteral("test.mcstructure"));
        QVERIFY(!raw.isEmpty());
        QString error;
        QVERIFY2(McstructureVolumeSource::validate(raw, error), qPrintable(error));
        QVERIFY(error.isEmpty());
    }

    void validate_invalid() {
        QString error;
        QVERIFY(!McstructureVolumeSource::validate({}, error));
        QVERIFY(!error.isEmpty());

        const QByteArray valid = readFixture(QStringLiteral("test.mcstructure"));
        QVERIFY(!McstructureVolumeSource::validate(valid.left(valid.size() / 2), error));
        QVERIFY(!error.isEmpty());

        const auto empty = bl::mcstructure_builder(bl::block_pos{0, 0, 0}, bl::block_pos{0, 0, 0}, 2).build();
        const std::string empty_data = empty.serialize();
        const QByteArray empty_raw(empty_data.data(), static_cast<qsizetype>(empty_data.size()));
        QVERIFY(!McstructureVolumeSource::validate(empty_raw, error));
        QVERIFY(!error.isEmpty());
    }

    void load_fromBytes() {
        const QByteArray raw = readFixture(QStringLiteral("test2.mcstructure"));
        QVERIFY(!raw.isEmpty());
        int last_progress = 0;
        const BlockVolumeLoadResult result =
            McstructureVolumeSource::loadStructure(BlockVolumeRequest(raw), [&last_progress](int progress) { last_progress = progress; });
        QVERIFY2(result.valid(), qPrintable(result.error));
        QVERIFY(result.volume);
        QVERIFY(result.volume->scene);
        QVERIFY(result.volume->structure);
        QVERIFY(result.volume->structure->size_x() > 0);
        QVERIFY(result.volume->structure->size_y() > 0);
        QVERIFY(result.volume->structure->size_z() > 0);
        QCOMPARE(last_progress, 100);
    }

    void load_fromFile() {
        BlockVolumeController controller(std::make_unique<McstructureVolumeSource>(), *context_);
        QSignalSpy failed(&controller, &BlockVolumeController::loadFailed);
        controller.load(fixtureUrl(QStringLiteral("test.mcstructure")));
        QVERIFY(waitUntil([&] { return !controller.busy(); }));
        QVERIFY2(controller.volume() != nullptr, qPrintable(controller.errorMessage()));
        QVERIFY(failed.isEmpty());
        QVERIFY(controller.hasVoxelModel());
    }

    void load_large() {
        const QByteArray raw = readFixture(QStringLiteral("64_384_64.mcstructure"));
        QVERIFY(!raw.isEmpty());
        const BlockVolumeLoadResult result = McstructureVolumeSource::loadStructure(BlockVolumeRequest(raw), [](int) {});
        QVERIFY2(result.valid(), qPrintable(result.error));
        QCOMPARE(result.volume->structure->size_x(), 64);
        QCOMPARE(result.volume->structure->size_y(), 384);
        QCOMPARE(result.volume->structure->size_z(), 64);
        QCOMPARE(result.volume->scene->modelSize, QVector3D(64, 384, 64));
    }

    void export_roundTrip() {
        const QByteArray raw = readFixture(QStringLiteral("small_all.mcstructure"));
        const BlockVolumeLoadResult loaded = McstructureVolumeSource::loadStructure(BlockVolumeRequest(raw), [](int) {});
        QVERIFY2(loaded.valid(), qPrintable(loaded.error));
        const auto* structure = loaded.volume->structure.get();
        const bl::block_box bounds =
            bl::block_box::from_min_and_size({0, 0, 0}, structure->size_x(), structure->size_y(), structure->size_z());
        const std::string exported =
            McstructureVolumeSource{}.exportStructure(*loaded.volume, bounds, StructureExportOptions{.useNewFormat = true});
        QVERIFY(!exported.empty());

        const QByteArray exported_raw(exported.data(), static_cast<qsizetype>(exported.size()));
        QString error;
        QVERIFY2(McstructureVolumeSource::validate(exported_raw, error), qPrintable(error));
        const BlockVolumeLoadResult round_trip = McstructureVolumeSource::loadStructure(BlockVolumeRequest(exported_raw), [](int) {});
        QVERIFY2(round_trip.valid(), qPrintable(round_trip.error));
        QCOMPARE(round_trip.volume->structure->size_x(), structure->size_x());
        QCOMPARE(round_trip.volume->structure->size_y(), structure->size_y());
        QCOMPARE(round_trip.volume->structure->size_z(), structure->size_z());
    }

    void exportGlb() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        BlockVolumeController controller(std::make_unique<McstructureVolumeSource>(), *context_);
        controller.load(fixtureUrl(QStringLiteral("test.mcstructure")));
        QVERIFY(waitUntil([&] { return !controller.busy(); }));
        QVERIFY2(controller.hasVoxelModel(), qPrintable(controller.errorMessage()));

        const auto scene = controller.voxelScene();
        QSignalSpy finished(&controller, &BlockVolumeController::exportFinished);
        const QUrl output = QUrl::fromLocalFile(directory.filePath(QStringLiteral("structure.glb")));
        QVERIFY(controller.exportGlb(output, QVector3D(0, 0, 0), scene->modelSize, true));
        QVERIFY(waitUntil([&] { return !controller.busy() && !finished.isEmpty(); }));
        QCOMPARE(finished.first().at(1).toString(), QString());

        QFile file(output.toLocalFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray header = file.read(12);
        QCOMPARE(header.left(4), QByteArray("glTF"));
        QCOMPARE(qFromLittleEndian<quint32>(header.constData() + 4), 2u);
        QCOMPARE(qFromLittleEndian<quint32>(header.constData() + 8), static_cast<quint32>(file.size()));
    }

   private:
    std::unique_ptr<AppContext> context_;
};

QTEST_MAIN(TstMcstructure)
#include "tst_mcstructure.moc"

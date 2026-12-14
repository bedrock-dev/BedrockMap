#include "controller/blockvolumecontroller.h"

#include <QFileInfo>
#include <QIODevice>
#include <QMetaObject>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

#include "base/appcontext.h"
#include "base/binaryclipboard.h"
#include "io/vfs.h"
#include "loguru/loguru.hpp"

namespace {
    QString structureExportLogFields(const StructureExportOptions& options) {
        return QStringLiteral("entities=%1, newFormat=%2, air=%3, structureVoid=%4")
            .arg(options.includeEntities)
            .arg(options.useNewFormat)
            .arg(options.includeAir)
            .arg(options.includeStructureVoid);
    }

    void logChunkAreaEvent(loguru::Verbosity verbosity, const char* state, const ChunkArea& area, const QString& fields = {}) {
        if (fields.isEmpty()) {
            VLOG_F(verbosity, "3D view %s: chunks=(%d, %d)-(%d, %d), chunkCount=%lld, dimension=%d", state, area.minChunkX, area.minChunkZ,
                   area.maxChunkX, area.maxChunkZ, static_cast<long long>(area.chunkCount()), area.dimension);
            return;
        }
        VLOG_F(verbosity, "3D view %s: chunks=(%d, %d)-(%d, %d), chunkCount=%lld, dimension=%d, %s", state, area.minChunkX, area.minChunkZ,
               area.maxChunkX, area.maxChunkZ, static_cast<long long>(area.chunkCount()), area.dimension, fields.toStdString().c_str());
    }

    void logBlockBoundsEvent(loguru::Verbosity verbosity, const char* state, const char* action, const bl::block_box& bounds,
                             const QString& fields = {}) {
        if (fields.isEmpty()) {
            VLOG_F(verbosity, "3D %s %s: bounds=%s", action, state, bounds.to_string().c_str());
            return;
        }
        VLOG_F(verbosity, "3D %s %s: bounds=%s, %s", action, state, bounds.to_string().c_str(), fields.toStdString().c_str());
    }
}  // namespace

BlockVolumeController::BlockVolumeController(std::unique_ptr<BlockVolumeSource> source, AppContext& context, QObject* parent)
    : VoxelSceneController(parent), source_(std::move(source)), context_(context) {
    connect(&watcher_, &QFutureWatcherBase::finished, this, &BlockVolumeController::finishOperation);
}

BlockVolumeController::~BlockVolumeController() {
    if (watcher_.isRunning()) watcher_.waitForFinished();
}

void BlockVolumeController::run(Operation operation, Task task, Failure onFailure) {
    setOperation(operation);
    // Any exception escaping a task becomes its failure completion, so the
    // operation always returns to None in finishOperation().
    watcher_.setFuture(QtConcurrent::run([task = std::move(task), onFailure = std::move(onFailure)]() -> std::function<void()> {
        QString detail;
        try {
            return task();
        } catch (const std::exception& error) {
            detail = QString::fromUtf8(error.what());
        } catch (...) {
        }
        return [onFailure, detail] { onFailure(detail); };
    }));
}

void BlockVolumeController::finishOperation() {
    // setLoader() may already have drained and reset this operation.
    if (operation_ == Operation::None) return;
    const bool superseded = operation_ == Operation::Loading && pending_load_;
    auto finish = watcher_.result();
    setOperation(Operation::None);
    if (superseded) {
        std::exchange(pending_load_, {})();
        return;
    }
    if (finish) finish();
}

void BlockVolumeController::setOperation(Operation operation) {
    if (operation_ == operation) return;
    const bool was_loading = loading();
    operation_ = operation;
    emit operationChanged();
    if (was_loading != loading()) emit loadingChanged();
}

std::optional<bl::block_box> BlockVolumeController::selectionBounds(const QVector3D& minimum, const QVector3D& maximum) const {
    const auto scene = voxelScene();
    if (!scene) return std::nullopt;
    // Validate before converting floating-point QML coordinates to integers.
    for (int axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(minimum[axis]) || !std::isfinite(maximum[axis]) || minimum[axis] < 0 || maximum[axis] > scene->modelSize[axis] ||
            minimum[axis] >= maximum[axis])
            return std::nullopt;
    }
    const bl::block_box bounds{{qRound(minimum.x()), qRound(minimum.y()), qRound(minimum.z())},
                               {qRound(maximum.x()), qRound(maximum.y()), qRound(maximum.z())}};
    return bounds.is_valid() ? std::optional<bl::block_box>(bounds) : std::nullopt;
}

QUrl BlockVolumeController::withDefaultSuffix(const QUrl& url, const QString& suffix) {
    // Content-provider URLs already name a document created by the Android picker.
    if (!url.isLocalFile()) return url;
    QString path = url.toLocalFile();
    if (QFileInfo(path).suffix().isEmpty()) path += QLatin1Char('.') + suffix;
    return QUrl::fromLocalFile(path);
}

void BlockVolumeController::load(BlockVolumeRequest request) {
    if (!source_) return;
    if (loading()) {
        pending_load_ = [this, request = std::move(request)]() mutable { startLoad(std::move(request), false); };
        return;
    }
    if (busy()) return;
    startLoad(std::move(request), false);
}

void BlockVolumeController::openArea(int minChunkX, int minChunkZ, int maxChunkX, int maxChunkZ, int dimension) {
    openArea(ChunkArea{minChunkX, minChunkZ, maxChunkX, maxChunkZ, dimension});
}

void BlockVolumeController::openArea(const ChunkArea& area) {
    if (importPreviewActive()) {
        LOG_F(WARNING, "3D view open ignored: import preview is active");
        return;
    }
    if (!area.valid()) {
        LOG_F(WARNING, "3D view open ignored: invalid chunk area");
        return;
    }
    logChunkAreaEvent(loguru::Verbosity_INFO, "open requested", area);
    load(area);
}

void BlockVolumeController::clearPreview() {
    if (loading()) {
        pending_load_ = [this] { clearPreview(); };
        return;
    }
    if (!volume_ && !import_volume_) return;
    volume_.reset();
    import_volume_.reset();
    error_.clear();
    setLoadProgress(0);
    emit statusChanged();
    emit voxelChanged();
    emit importPreviewChanged();
    emit overlayChanged();
}

void BlockVolumeController::startLoad(BlockVolumeRequest request, bool keepScene) {
    request_ = std::move(request);
    error_.clear();
    setLoadProgress(0);
    if (!keepScene) {
        volume_.reset();
        emit voxelChanged();
    }
    emit statusChanged();

    auto* source = source_.get();
    run(
        Operation::Loading,
        [this, source, request = request_, report = progressReporter()]() -> std::function<void()> {
            auto result = source->load(request, report);
            if (!result.valid() && result.error.isEmpty()) result.error = tr("Could not build the block volume.");
            return [this, result] { applyLoad(result); };
        },
        [this](const QString& detail) {
            BlockVolumeLoadResult result;
            result.error =
                detail.isEmpty() ? tr("Could not build the block volume.") : tr("Could not build the block volume: %1").arg(detail);
            applyLoad(result);
        });
}

void BlockVolumeController::applyLoad(const BlockVolumeLoadResult& result) {
    error_ = result.error;
    volume_ = result.valid() ? result.volume : nullptr;
    setLoadProgress(volume_ ? 100 : 0);
    emit statusChanged();
    emit voxelChanged();
    if (!error_.isEmpty()) {
        if (blockVolumeEditingEnabled()) LOG_F(WARNING, "3D view load failed: error=%s", error_.toStdString().c_str());
        emit loadFailed(error_);
        return;
    }
    if (const auto* area = std::get_if<ChunkArea>(&request_)) {
        const auto size = volume_ ? volume_->scene->modelSize : QVector3D{};
        logChunkAreaEvent(loguru::Verbosity_INFO, "loaded", *area,
                          QStringLiteral("size=(%1, %2, %3)").arg(size.x()).arg(size.y()).arg(size.z()));
    }
}

bool BlockVolumeController::importStructure(const QUrl& url) {
    if (url.isEmpty()) return false;
    const bool started = beginImport(url);
    if (started) LOG_F(INFO, "3D structure import requested: source=%s", url.toString(QUrl::FullyEncoded).toStdString().c_str());
    return started;
}

bool BlockVolumeController::pasteStructure() {
    if (!blockVolumeEditingEnabled() || busy() || !volume_) return false;
    const QByteArray raw = context_.binaryClipboard().read(BinaryClipboard::PayloadKind::Mcstructure);
    if (raw.isEmpty()) {
        emit importFailed(tr("The clipboard does not contain a copied structure."));
        return false;
    }
    const bool started = beginImport(raw);
    if (started) LOG_F(INFO, "3D structure paste requested: payloadBytes=%lld", static_cast<long long>(raw.size()));
    return started;
}

bool BlockVolumeController::beginImport(BlockVolumeRequest request) {
    if (!blockVolumeEditingEnabled() || busy() || !volume_) return false;
    clearImport();
    error_.clear();
    setLoadProgress(0);
    auto* source = source_.get();
    run(
        Operation::ImportLoading,
        [this, source, request = std::move(request), report = progressReporter()]() -> std::function<void()> {
            return [this, result = source->load(request, report)] { applyImportLoad(result); };
        },
        [this](const QString& detail) {
            BlockVolumeLoadResult result;
            if (!detail.isEmpty()) result.error = tr("Could not read the import structure: %1").arg(detail);
            applyImportLoad(result);
        });
    return true;
}

void BlockVolumeController::applyImportLoad(const BlockVolumeLoadResult& result) {
    if (!result.valid() || !result.volume->structure) {
        const QString message = !result.error.isEmpty() ? result.error : tr("Could not read the import structure.");
        emit importFailed(message);
        return;
    }
    import_volume_ = result.volume;
    const auto size = import_volume_->scene->modelSize;
    LOG_F(INFO, "3D structure import preview loaded: size=(%g, %g, %g)", size.x(), size.y(), size.z());
    setLoadProgress(100);
    emit importPreviewChanged();
    emit overlayChanged();
}

bool BlockVolumeController::beginStructureExport(Operation operation, const QVector3D& minimum, const QVector3D& maximum,
                                                 const StructureExportOptions& options, StructureExportCompletion completion,
                                                 Failure onFailure) {
    const auto bounds = selectionBounds(minimum, maximum);
    if (!source_ || !volume_ || !hasVoxelModel() || busy() || !bounds) return false;
    auto* source = source_.get();
    run(
        operation,
        [source, volume = volume_, bounds = *bounds, options, completion = std::move(completion)]() -> std::function<void()> {
            return completion(source->exportStructure(*volume, bounds, options));
        },
        std::move(onFailure));
    return true;
}

bool BlockVolumeController::copySelection(const QVector3D& minimum, const QVector3D& maximum, bool copyEntities, bool useNewFormat,
                                          bool includeAir, bool includeStructureVoid) {
    return copySelection(minimum, maximum,
                         StructureExportOptions{.includeEntities = copyEntities,
                                                .includeAir = includeAir,
                                                .includeStructureVoid = includeStructureVoid,
                                                .useNewFormat = useNewFormat});
}

bool BlockVolumeController::copySelection(const QVector3D& minimum, const QVector3D& maximum, const StructureExportOptions& options) {
    const auto bounds = selectionBounds(minimum, maximum);
    if (!bounds) return false;
    const QString fields = structureExportLogFields(options);
    const bool started = beginStructureExport(
        Operation::Copying, minimum, maximum, options,
        [this, bounds = *bounds, fields](std::string raw) -> std::function<void()> {
            QByteArray payload(raw.data(), static_cast<qsizetype>(raw.size()));
            return [this, payload = std::move(payload), bounds, fields] {
                if (payload.isEmpty()) {
                    emit copyFailed(tr("Could not copy the selected blocks."));
                } else if (!context_.binaryClipboard().write(BinaryClipboard::PayloadKind::Mcstructure, payload)) {
                    emit copyFailed(tr("The clipboard is not available."));
                } else {
                    logBlockBoundsEvent(loguru::Verbosity_INFO, "finished", "selection copy", bounds,
                                        QStringLiteral("%1, payloadBytes=%2").arg(fields).arg(payload.size()));
                    emit copyFinished();
                }
            };
        },
        [this](const QString&) { emit copyFailed(tr("Could not copy the selected blocks.")); });
    if (started) logBlockBoundsEvent(loguru::Verbosity_INFO, "started", "selection copy", *bounds, fields);
    return started;
}

bool BlockVolumeController::commitImport(const QVector3D& minimum, const QVector3D& maximum, bool importEntities,
                                         bool replaceNonAirBlocks) {
    return commitImport(minimum, maximum,
                        StructureImportOptions{.includeEntities = importEntities, .replaceNonAirBlocks = replaceNonAirBlocks});
}

bool BlockVolumeController::commitImport(const QVector3D& minimum, const QVector3D& maximum, const StructureImportOptions& options) {
    if (!source_ || !volume_ || !import_volume_ || busy()) return false;
    for (int axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(minimum[axis]) || !std::isfinite(maximum[axis]) ||
            maximum[axis] - minimum[axis] != import_volume_->scene->modelSize[axis])
            return false;
    }
    const bl::block_box bounds{{qRound(minimum.x()), qRound(minimum.y()), qRound(minimum.z())},
                               {qRound(maximum.x()), qRound(maximum.y()), qRound(maximum.z())}};
    if (!bounds.is_valid()) return false;

    const auto import_size = import_volume_->scene->modelSize;
    logBlockBoundsEvent(loguru::Verbosity_INFO, "started", "structure import", bounds,
                        QStringLiteral("size=(%1, %2, %3), entities=%4, replaceNonAir=%5")
                            .arg(import_size.x())
                            .arg(import_size.y())
                            .arg(import_size.z())
                            .arg(options.includeEntities)
                            .arg(options.replaceNonAirBlocks));
    auto* source = source_.get();
    const auto reportProgress = progressReporter();
    const auto finish = [this](const BlockVolumeMutationResult& result) {
        applyMutation(result, tr("Could not import the structure."), true);
    };
    setLoadProgress(0);
    run(
        Operation::Importing,
        [source, target = volume_, import = import_volume_, bounds, options, finish, reportProgress]() -> std::function<void()> {
            return [finish, result = source->commitImport(*target, *import, bounds, options, reportProgress)] { finish(result); };
        },
        [finish](const QString&) { finish({}); });
    return true;
}

void BlockVolumeController::cancelImport() {
    if (importing() || !import_volume_) return;
    clearImport();
}

bool BlockVolumeController::deleteBlockVolumeAsync(const QVector3D& minimum, const QVector3D& maximum, bool deleteEntities) {
    const auto bounds = selectionBounds(minimum, maximum);
    if (!blockVolumeEditingEnabled() || busy() || !bounds) return false;
    logBlockBoundsEvent(loguru::Verbosity_INFO, "started", "block delete", *bounds, QStringLiteral("entities=%1").arg(deleteEntities));
    auto* source = source_.get();
    const auto finish = [this](const BlockVolumeMutationResult& result) {
        applyMutation(result, tr("Could not delete the selected blocks."), false);
    };
    run(
        Operation::Deleting,
        [source, volume = volume_, bounds = *bounds, deleteEntities, finish]() -> std::function<void()> {
            return [finish, result = source->deleteBlocks(*volume, bounds, deleteEntities)] { finish(result); };
        },
        [finish](const QString&) { finish({}); });
    return true;
}

void BlockVolumeController::applyMutation(const BlockVolumeMutationResult& result, const QString& failure, bool import) {
    if (!result.success) {
        const QString message = result.error.isEmpty() ? failure : result.error;
        if (import)
            emit importFailed(message);
        else
            emit deleteFailed(message);
        return;
    }
    const QRect bounds = result.region.boundingRect();
    LOG_F(INFO, "3D mutation finished: operation=%s, dimension=%d, rects=%lld, bounds=(%d, %d)-(%d, %d), success=1",
          import ? "import" : "delete", result.dimension, static_cast<long long>(result.region.rectCount()), bounds.left(), bounds.top(),
          bounds.right(), bounds.bottom());
    if (import) {
        import_volume_.reset();
        emit importPreviewChanged();
        emit overlayChanged();
    }
    // Keep the current scene visible until the edited volume has been rebuilt.
    startLoad(request_, true);
    if (import) emit importFinished();
}

bool BlockVolumeController::exportMcstructure(const QUrl& url, const QVector3D& minimum, const QVector3D& maximum, bool exportEntities,
                                              bool useNewFormat, bool includeAir, bool includeStructureVoid) {
    return exportMcstructure(url, minimum, maximum,
                             StructureExportOptions{.includeEntities = exportEntities,
                                                    .includeAir = includeAir,
                                                    .includeStructureVoid = includeStructureVoid,
                                                    .useNewFormat = useNewFormat});
}

bool BlockVolumeController::exportMcstructure(const QUrl& url, const QVector3D& minimum, const QVector3D& maximum,
                                              const StructureExportOptions& options) {
    if (url.isEmpty()) return false;
    const auto bounds = selectionBounds(minimum, maximum);
    if (!bounds) return false;
    const QUrl output = withDefaultSuffix(url, QStringLiteral("mcstructure"));
    const QString output_text = output.toString(QUrl::FullyEncoded);
    const QString fields = QStringLiteral("output=%1, %2").arg(output_text, structureExportLogFields(options));
    const bool started = beginStructureExport(
        Operation::Exporting, minimum, maximum, options,
        [this, output, bounds = *bounds, fields](std::string raw) -> std::function<void()> {
            QString error;
            if (raw.empty()) {
                error = tr("Could not generate the structure data.");
            } else if (const QString write_error = io::fileSystem().writeStream(
                           output,
                           [&raw](QIODevice& file) {
                               return file.write(raw.data(), static_cast<qint64>(raw.size())) == static_cast<qint64>(raw.size())
                                          ? QString{}
                                          : file.errorString();
                           });
                       !write_error.isEmpty()) {
                error = tr("Could not export the structure: %1").arg(write_error);
            }
            if (error.isEmpty())
                logBlockBoundsEvent(loguru::Verbosity_INFO, "finished", "mcstructure export", bounds,
                                    QStringLiteral("%1, payloadBytes=%2").arg(fields).arg(static_cast<qint64>(raw.size())));
            return [this, output, error] { emit exportFinished(output, error); };
        },
        [this, output](const QString& detail) {
            const QString error =
                detail.isEmpty() ? tr("Could not generate the structure data.") : tr("Could not export the structure: %1").arg(detail);
            emit exportFinished(output, error);
        });
    if (started) logBlockBoundsEvent(loguru::Verbosity_INFO, "started", "mcstructure export", *bounds, fields);
    return started;
}

bool BlockVolumeController::exportGlb(const QUrl& url, const QVector3D& minimum, const QVector3D& maximum, bool compressMesh) {
    const auto bounds = selectionBounds(minimum, maximum);
    const auto scene = voxelScene();
    if (url.isEmpty() || busy() || !hasVoxelModel() || !bounds) return false;
    const QUrl output = withDefaultSuffix(url, QStringLiteral("glb"));
    const QString fields = QStringLiteral("output=%1, compressMesh=%2").arg(output.toString(QUrl::FullyEncoded)).arg(compressMesh);
    logBlockBoundsEvent(loguru::Verbosity_INFO, "started", "GLB export", *bounds, fields);
    // Capture the immutable preview, so navigating or closing the session cannot
    // invalidate an export or make it read a different version of the world.
    run(
        Operation::Exporting,
        [this, scene, bounds = *bounds, output, compressMesh, fields]() -> std::function<void()> {
            QString error;
            const auto mesh = VoxelMeshBuffers::fromGrid(scene->voxels, bounds);
            if (!mesh.exportGlb(output, compressMesh, &error) && error.isEmpty()) error = tr("Could not export GLB.");
            if (error.isEmpty()) logBlockBoundsEvent(loguru::Verbosity_INFO, "finished", "GLB export", bounds, fields);
            return [this, output, error] { emit exportFinished(output, error); };
        },
        [this, output](const QString& detail) {
            const QString error = detail.isEmpty() ? tr("Could not export GLB.") : tr("Could not export GLB: %1").arg(detail);
            emit exportFinished(output, error);
        });
    return true;
}

QFuture<void> BlockVolumeController::prepareClose() {
    pending_load_ = {};
    closing_ = true;
    disconnect(&watcher_, nullptr, this, nullptr);
    return watcher_.future();
}

void BlockVolumeController::setLoader(AsyncLevelLoader* loader) {
    if (watcher_.isRunning()) watcher_.waitForFinished();
    pending_load_ = {};
    setOperation(Operation::None);
    if (source_) source_->setLevelLoader(loader);
    if (loader) return;
    volume_.reset();
    import_volume_.reset();
    error_.clear();
    setLoadProgress(0);
    emit importPreviewChanged();
    emit overlayChanged();
    emit statusChanged();
    emit voxelChanged();
}

void BlockVolumeController::clearImport() {
    if (!import_volume_) return;
    import_volume_.reset();
    emit importPreviewChanged();
    emit overlayChanged();
}

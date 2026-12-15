#include "controller/worldsession.h"

#include <QFileInfo>
#include <QtConcurrent>

#include "base/appcontext.h"
#include "base/config.h"
#include "base/platform.h"
#include "controller/worldvolumesource.h"
#include "io/vfs.h"
#include "loader/asynclevelloader.h"
#include "loader/worlddatabase.h"
#include "loguru/loguru.hpp"
#include "nbt.h"

WorldSession::WorldSession(QString path, QString title, AppContext& context, QObject* parent)
    : WorkspaceSession(QStringLiteral("world"), io::canonicalLocalPath(path),
                       title.isEmpty() ? QStringLiteral("World workspace") : std::move(title), parent),
      context_(context),
      map_view_state_(this),
      map_controller_(map_view_state_, context, this),
      chunk_editor_(this),
      voxel_view_(std::make_unique<WorldVolumeSource>(), context, this),
      global_data_(context, this) {
    chunk_editor_.setClipboard(&context.binaryClipboard());
    connect(&open_watcher_, &QFutureWatcher<OpenError>::finished, this, &WorldSession::onOpenFinished);
    connect(&save_watcher_, &QFutureWatcher<CommitResult>::finished, this, &WorldSession::onSaveFinished);
    connect(&global_data_, &GlobalDataController::dirtyChanged, this, &WorldSession::refreshDirty);
    connect(&global_data_, &GlobalDataController::sectionsChanged, this, &WorldSession::titleBarActionsChanged);
    connect(&chunk_editor_, &ChunkEditorController::dirtyChanged, this, &WorldSession::refreshDirty);
    connect(this, &WorkspaceSession::savingChanged, this, &WorldSession::refreshCapabilities);
    connect(this, &WorldSession::readyChanged, this, &WorldSession::refreshCapabilities);
    connect(&map_controller_, &MapController::operationChanged, this, &WorldSession::canSaveChanged);
    connect(this, &WorldSession::canSaveChanged, this, &WorkspaceSession::titleBarActionsChanged);
    connect(this, &WorldSession::workspaceSectionChanged, this, &WorkspaceSession::titleBarActionsChanged);
    connect(&map_controller_, &MapController::mapDataChanged, this, [this](const QRegion& region, int dimension) {
        if (terrain_data_) terrain_data_->invalidateRegions(region, dimension);
    });
    connect(&map_controller_, &MapController::mapFilterChanged, this, [this] {
        if (terrain_data_) terrain_data_->reload();
    });
    connect(&voxel_view_, &BlockVolumeController::operationChanged, this, &WorldSession::refreshCapabilities);
    connect(&voxel_view_, &BlockVolumeController::importPreviewChanged, this, &WorldSession::refreshCapabilities);
}

WorldSession::~WorldSession() { close(); }

void WorldSession::setWorkspaceSection(int section) {
    if (section < 0 || workspace_section_ == section) return;
    workspace_section_ = section;
    emit workspaceSectionChanged();
}

void WorldSession::setWorkspaceRoute(const QString& route) {
    if (workspace_route_ == route) return;
    workspace_route_ = route;
    emit workspaceRouteChanged();
}

void WorldSession::setActive(bool active) {
    if (closing_ && active) return;
    if (this->active() == active) return;
    WorkspaceSession::setActive(active);
    if (terrain_data_) terrain_data_->setActive(active);
}

void WorldSession::ensureTerrainData() {
    if (closing_ || terrain_data_) return;
    terrain_data_ = std::make_unique<TerrainDataProvider>(context_.resources(), this);
    // The session may already be active when its renderer-independent provider
    // is created. In that case no later activeChanged signal will arrive.
    terrain_data_->setActive(active());
}

void WorldSession::open() {
    if (closing_) return;
    if (state_ == State::Running || state_ == State::Succeeded) return;
    if (path().isEmpty()) {
        open_error_ = OpenError::PathUnavailable;
        setState(State::Failed);
        return;
    }
    open_error_ = OpenError::None;
    setProgress(0);
    setIndexProgress(0, 0);
    setIndexLoading(setting::current().preloadAllChunkCoords);
    setState(State::Running);
    opening_loader_ = std::make_unique<AsyncLevelLoader>();
    opening_loader_->setPreloadAllChunkCoords(setting::current().preloadAllChunkCoords);
    opening_loader_->setChunkOverviewEnabled(setting::current().chunkOverviewEnabled);
    connect(opening_loader_.get(), &AsyncLevelLoader::chunkCoordsPreloadProgress, this, [this](qulonglong scannedKeys, qulonglong chunks) {
        if (!closing_) setIndexProgress(scannedKeys, chunks);
    });
    connect(opening_loader_.get(), &AsyncLevelLoader::chunkCoordsPreloadFinished, this, [this] {
        if (closing_) return;
        setProgress(100);
        setIndexLoading(false);
    });
    connect(opening_loader_.get(), &AsyncLevelLoader::chunkCoordsPreloadFailed, this, [this](const QString& error) {
        if (closing_) return;
        setIndexProgress(0, 0);
        setProgress(100);
        emit indexFailed(error);
        setIndexLoading(false);
    });
    auto* loader = opening_loader_.get();
    const auto native_path = path().toStdString();
    const auto xor_settings = world_database::XorSettings::current();
    LOG_F(INFO, "World open started: path=%s, xorMode=%d, preloadChunkCoords=%d, chunkOverview=%d, loadGlobalData=%d", native_path.c_str(),
          xor_settings.mode, setting::current().preloadAllChunkCoords, setting::current().chunkOverviewEnabled,
          setting::current().loadGlobalData);
    open_watcher_.setFuture(QtConcurrent::run([loader, native_path, xor_settings] {
        return world_database::open(QString::fromStdString(native_path), xor_settings,
                                    [loader, &native_path](const std::string& key, std::shared_ptr<leveldb::Env> env) {
                                        return loader->open(native_path, key, std::move(env));
                                    });
    }));
}

QFuture<void> WorldSession::prepareClose() {
    if (closing_) return draining_;
    LOG_F(INFO, "World close started: path=%s, dirty=%d, saving=%d, openPending=%d, savePending=%d", path().toStdString().c_str(),
          isDirty(), saving(), open_watcher_.isRunning(), save_watcher_.isRunning());
    closing_ = true;
    refreshCapabilities();
    setActive(false);
    // Unload QML pages before clearing any controller's data. Watcher results
    // queued before close must never publish into this session again.
    if (state_ != State::Idle) setState(State::Cancelled);
    if (loader_) loader_->setRenderActive(false);
    auto* loader = loader_ ? loader_.get() : opening_loader_.get();
    auto background = loader ? QtConcurrent::run([loader, terrain = terrain_data_.get(), opening = open_watcher_.future()]() mutable {
        opening.waitForFinished();
        loader->waitForBackgroundTasks();
        if (terrain) terrain->waitForBackgroundTasks();
    })
                             : QFuture<void>{};
    draining_ = QtFuture::whenAll(background, save_watcher_.future(), map_controller_.prepareClose(), global_data_.requestStop(),
                                  chunk_editor_.prepareClose(), voxel_view_.prepareClose());
    return draining_;
}

void WorldSession::close() {
    if (closed_) return;
    closed_ = true;
    // Direct close and application shutdown must also work without an event loop.
    prepareClose().waitForFinished();
    global_data_.stopAndWait();
    chunk_editor_.clear();
    voxel_view_.setLoader(nullptr);
    if (loader_) {
        if (terrain_data_) terrain_data_->setLoader(nullptr);
        loader_->close();
        loader_.reset();
    }
    if (opening_loader_) {
        opening_loader_->close();
        opening_loader_.reset();
    }
    LOG_F(INFO, "World closed: path=%s", path().toStdString().c_str());
    emit closed();
}

void WorldSession::onOpenFinished() {
    if (closing_) return;
    if (const OpenError error = open_watcher_.result(); error != OpenError::None) {
        opening_loader_.reset();
        open_error_ = error;
        setState(State::Failed);
        return;
    }
    loader_ = std::move(opening_loader_);
    chunk_editor_.setLoader(loader_.get());
    voxel_view_.setLoader(loader_.get());
    if (terrain_data_) terrain_data_->setLoader(loader_.get());
    // Install the terrain provider first. MapController emits worldStateChanged
    // when its loader is attached, which is the signal used by QML terrain
    // items to issue their initial viewport requests.
    map_controller_.setLevelLoader(loader_.get());
    connect(loader_.get(), &AsyncLevelLoader::dirtyChanged, this, &WorldSession::refreshDirty);
    if (setting::current().loadGlobalData) {
        auto* level_root = loader_->level().dat().root();
        global_data_.start(loader_.get(), level_root);
    }
    setProgress(100);
    setState(State::Succeeded);
    LOG_F(INFO, "World opened: path=%s, scannedKeys=%llu, indexedChunks=%llu, preloadChunkCoords=%d, chunkOverview=%d, writeAccess=1",
          path().toStdString().c_str(), static_cast<unsigned long long>(scanned_keys_), static_cast<unsigned long long>(indexed_chunks_),
          loader_->preloadAllChunkCoords(), loader_->chunkOverviewEnabled());
    emit opened();
}

void WorldSession::refreshCapabilities() {
    // Loading a read-only preview may overlap map edits.
    map_controller_.setEditingBlocked(closing_ || !ready() || saving() || (voxel_view_.busy() && !voxel_view_.loading()) ||
                                      voxel_view_.importPreviewActive());
    emit canSaveChanged();
}

QString WorldSession::saveBlockReason() const {
    if (closing_ || !ready() || !loader_ || !loader_->isOpen()) return tr("The world database is not open.");
    if (saving()) return tr("Saving…");
    if (map_controller_.operationRunning()) return tr("Wait for the current map operation to finish before saving.");
    if (voxel_view_.busy() || voxel_view_.importPreviewActive())
        return tr("Wait for the current 3D view operation to finish before saving.");
    return {};
}

WorkspaceSession::SaveResult WorldSession::requestSave(const QUrl& destination) {
    if (!destination.isEmpty()) return SaveResult::Failed;
    if (const auto reason = saveBlockReason(); !reason.isEmpty()) {
        if (!saving()) emit saveFailed(reason);
        return SaveResult::Failed;
    }
    QString global_error;
    pending_global_modifies_ = global_data_.collectLevelDbChanges(&global_error);
    if (!global_error.isEmpty()) {
        emit saveFailed(global_error);
        refreshDirty();
        return SaveResult::Failed;
    }
    if (chunk_editor_.dirty() && !chunk_editor_.saveToCache()) {
        pending_global_modifies_.clear();
        emit saveFailed(chunk_editor_.errorMessage());
        return SaveResult::Failed;
    }
    pending_level_dat_ = global_data_.levelDatSnapshot();
    if (!loader_->isDirty() && pending_global_modifies_.empty() && !pending_level_dat_) {
        LOG_F(INFO, "World save skipped: path=%s, reason=no-changes", path().toStdString().c_str());
        refreshDirty();
        return SaveResult::Completed;
    }

    const auto [deleted_chunks, modified_chunks] = loader_->chunkModifyCounts();
    save_deleted_chunks_ = static_cast<qulonglong>(deleted_chunks);
    save_modified_chunks_ = static_cast<qulonglong>(modified_chunks);
    save_global_changes_ = static_cast<qulonglong>(pending_global_modifies_.size());
    const bool save_level_dat = pending_level_dat_ != nullptr;
    LOG_F(INFO, "World save started: path=%s, deletedChunks=%llu, modifiedChunks=%llu, globalChanges=%llu, levelDat=%d",
          path().toStdString().c_str(), static_cast<unsigned long long>(save_deleted_chunks_),
          static_cast<unsigned long long>(save_modified_chunks_), static_cast<unsigned long long>(save_global_changes_), save_level_dat);

    setSaving(true);
    auto* loader = loader_.get();
    const auto global_modifies = pending_global_modifies_;
    auto* level_dat = pending_level_dat_.get();
    save_watcher_.setFuture(
        QtConcurrent::run([loader, global_modifies, level_dat] { return loader->commitEdits(global_modifies, level_dat); }));
    return SaveResult::Started;
}

void WorldSession::onSaveFinished() {
    if (closing_) return;
    const CommitResult result = save_watcher_.result();
    if (result.success) {
        LOG_F(INFO, "World save finished: path=%s, success=1, deletedChunks=%llu, modifiedChunks=%llu, globalChanges=%llu",
              path().toStdString().c_str(), static_cast<unsigned long long>(save_deleted_chunks_),
              static_cast<unsigned long long>(save_modified_chunks_), static_cast<unsigned long long>(save_global_changes_));
        global_data_.markSaved();
    }

    save_deleted_chunks_ = 0;
    save_modified_chunks_ = 0;
    save_global_changes_ = 0;
    pending_level_dat_.reset();
    pending_global_modifies_.clear();
    refreshDirty();
    setSaving(false);
    if (result.success) {
        emit saved();
        return;
    }
    emit saveFailed(result.error.isEmpty() ? tr("Saving the world failed.") : result.error);
}

void WorldSession::refreshDirty() {
    if (closing_) return;
    const bool dirty = (loader_ && loader_->isDirty()) || global_data_.isDirty() || chunk_editor_.dirty();
    setDirty(dirty);
}

void WorldSession::setState(State state) {
    if (state_ == state) return;
    state_ = state;
    emit stateChanged();
    emit readyChanged();
}

void WorldSession::setProgress(int progress) {
    progress = qBound(0, progress, 100);
    if (progress_ == progress) return;
    progress_ = progress;
    emit progressChanged();
}

void WorldSession::setIndexLoading(bool loading) {
    if (index_loading_ == loading) return;
    index_loading_ = loading;
    emit indexLoadingChanged();
    emit readyChanged();
}

void WorldSession::setIndexProgress(qulonglong scannedKeys, qulonglong chunks) {
    if (scanned_keys_ == scannedKeys && indexed_chunks_ == chunks) return;
    scanned_keys_ = scannedKeys;
    indexed_chunks_ = chunks;
    emit indexProgressChanged();
}

QString WorldSession::errorMessage() const {
    QString name = title();
    if (name.isEmpty() || name == QStringLiteral("World workspace")) name = QFileInfo(path()).fileName();
    return world_database::errorMessage(open_error_, name);
}

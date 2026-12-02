#include "controller/worldsession.h"

#include <QFileInfo>
#include <QtConcurrent>

#include "base/appcontext.h"
#include "base/config.h"
#include "base/platform.h"
#include "controller/worldvolumesource.h"
#include "io/documentio.h"
#include "io/worldenvrouter.h"
#include "loader/asynclevelloader.h"
#include "loader/leveldbxor.h"
#include "loguru/loguru.hpp"
#include "nbt.h"

WorldSession::WorldSession(QString path, QString title, AppContext& context, QObject* parent)
    : WorkspaceSession(QStringLiteral("world"), io::DocumentIo::canonicalLocalPath(path),
                       title.isEmpty() ? QStringLiteral("World workspace") : std::move(title), parent),
      context_(context),
      map_view_state_(this),
      map_controller_(map_view_state_, context, this),
      chunk_editor_(this),
      voxel_view_(std::make_unique<WorldVolumeSource>(), context, this),
      global_data_(context, this) {
    chunk_editor_.setClipboard(&context.binaryClipboard());
    connect(&open_watcher_, &QFutureWatcher<OpenError>::finished, this, &WorldSession::onOpenFinished);
    connect(&save_watcher_, &QFutureWatcher<bool>::finished, this, &WorldSession::onSaveFinished);
    connect(&global_data_, &GlobalDataController::dirtyChanged, this, &WorldSession::refreshDirty);
    connect(&global_data_, &GlobalDataController::sectionsChanged, this, &WorldSession::titleBarActionsChanged);
    connect(&chunk_editor_, &ChunkEditorController::dirtyChanged, this, &WorldSession::refreshDirty);
    connect(&chunk_editor_, &ChunkEditorController::chunkSavedToCache, this,
            [this](int chunkX, int chunkZ, int dimension) { map_controller_.refreshRegions(QRegion(chunkX, chunkZ, 1, 1), dimension); });
    connect(this, &WorkspaceSession::savingChanged, this, &WorldSession::canSaveChanged);
    connect(this, &WorldSession::canSaveChanged, this, &WorkspaceSession::titleBarActionsChanged);
    connect(this, &WorldSession::workspaceSectionChanged, this, &WorkspaceSession::titleBarActionsChanged);
    connect(this, &WorkspaceSession::savingChanged, this, [this] { map_controller_.setEditingBlocked(closing_ || saving()); });
    connect(&map_controller_, &MapController::mapDataChanged, this, [this](const QRegion& region, int dimension) {
        if (terrain_data_) terrain_data_->invalidateRegions(region, dimension);
    });
    connect(&map_controller_, &MapController::mapFilterChanged, this, [this] {
        if (terrain_data_) terrain_data_->reload();
    });
    connect(&voxel_view_, &BlockVolumeController::regionsChanged, &map_controller_, &MapController::refreshRegions);
    const auto refreshVoxelEditingState = [this] {
        // Rebuilding the preview only reads the world, so map edits stay available meanwhile.
        map_controller_.setEditingBlocked(closing_ || saving() || (voxel_view_.busy() && !voxel_view_.loading()) ||
                                          voxel_view_.importPreviewActive());
        emit canSaveChanged();
    };
    connect(&voxel_view_, &BlockVolumeController::operationChanged, this, refreshVoxelEditingState);
    connect(&voxel_view_, &BlockVolumeController::importPreviewChanged, this, refreshVoxelEditingState);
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
    if (terrain_data_) return;
    terrain_data_ = std::make_unique<TerrainDataProvider>(this);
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
    opening_loader_ = std::make_unique<AsyncLevelLoader>(&context_.resources());
    opening_loader_->setPreloadAllChunkCoords(setting::current().preloadAllChunkCoords);
    opening_loader_->setChunkOverviewEnabled(setting::current().chunkOverviewEnabled);
    connect(opening_loader_.get(), &AsyncLevelLoader::chunkCoordsPreloadProgress, this,
            [this](qulonglong scannedKeys, qulonglong chunks) { setIndexProgress(scannedKeys, chunks); });
    connect(opening_loader_.get(), &AsyncLevelLoader::chunkCoordsPreloadFinished, this, [this] {
        setIndexProgress(scanned_keys_, indexed_chunks_);
        setProgress(100);
        setIndexLoading(false);
    });
    auto* loader = opening_loader_.get();
    const auto native_path = path().toStdString();
    const auto mode = setting::current().leveldbXorMode;
    const auto configured_key = setting::current().leveldbXorKey.toStdString();
    LOG_F(INFO, "World open started: path=%s, xorMode=%d, preloadChunkCoords=%d, chunkOverview=%d, loadGlobalData=%d", native_path.c_str(),
          mode, setting::current().preloadAllChunkCoords, setting::current().chunkOverviewEnabled, setting::current().loadGlobalData);
    open_watcher_.setFuture(QtConcurrent::run([loader, native_path, mode, configured_key] {
        auto env = io::makeWorldEnv(QString::fromStdString(native_path));
        if (!env) return OpenError::AccessUnavailable;
        const bool useConfiguredKey = mode != 0 && (mode == 1 || leveldb_xor::isEncrypted(QString::fromStdString(native_path)));
        const auto key = useConfiguredKey ? configured_key : std::string{};
        if (loader->open(native_path, key, env)) return OpenError::None;
        return env->writeAccessDenied() ? OpenError::WriteDenied : OpenError::DatabaseUnavailable;
    }));
}

void WorldSession::close() {
    if (closing_) return;
    LOG_F(INFO, "World close started: path=%s, dirty=%d, saving=%d, openPending=%d, savePending=%d", path().toStdString().c_str(),
          isDirty(), saving(), open_watcher_.isRunning(), save_watcher_.isRunning());
    closing_ = true;
    map_controller_.setEditingBlocked(true);
    setActive(false);
    // Unload QML pages before clearing any controller's data. Watcher results
    // queued before close must never publish into this session again.
    if (state_ != State::Idle) setState(State::Cancelled);
    if (open_watcher_.isRunning()) open_watcher_.waitForFinished();
    if (save_watcher_.isRunning()) save_watcher_.waitForFinished();
    map_controller_.waitForOperation();
    global_data_.stopAndWait();
    chunk_editor_.setLoader(nullptr);
    voxel_view_.setLoader(nullptr);
    if (loader_) {
        map_controller_.setLevelLoader(nullptr);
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
    if (!loader_->preloadAllChunkCoords()) {
        setIndexLoading(false);
    }
    setProgress(100);
    setState(State::Succeeded);
    LOG_F(INFO, "World opened: path=%s, scannedKeys=%llu, indexedChunks=%llu, preloadChunkCoords=%d, chunkOverview=%d, writeAccess=1",
          path().toStdString().c_str(), static_cast<unsigned long long>(scanned_keys_), static_cast<unsigned long long>(indexed_chunks_),
          loader_->preloadAllChunkCoords(), loader_->chunkOverviewEnabled());
    emit opened();
}

bool WorldSession::commit() {
    if (closing_ || saving()) return false;
    if (!loader_ || !loader_->isOpen()) {
        emit saveFailed(tr("The world database is not open."));
        return true;
    }
    if (map_controller_.operationRunning()) {
        emit saveFailed(tr("Wait for the current map operation to finish before saving."));
        return true;
    }
    if (voxel_view_.busy() || voxel_view_.importPreviewActive()) {
        emit saveFailed(tr("Wait for the current 3D view operation to finish before saving."));
        return true;
    }

    if (chunk_editor_.dirty()) {
        emit saveFailed(tr("Save chunk editor changes before saving the world."));
        refreshDirty();
        return true;
    }
    QString global_error;
    pending_global_modifies_ = global_data_.collectLevelDbChanges(&global_error);
    if (!global_error.isEmpty()) {
        emit saveFailed(global_error);
        refreshDirty();
        return true;
    }
    pending_level_dat_ = global_data_.levelDatSnapshot();
    if (!loader_->isDirty() && pending_global_modifies_.empty() && !pending_level_dat_) {
        LOG_F(INFO, "World save skipped: path=%s, reason=no-changes", path().toStdString().c_str());
        refreshDirty();
        return true;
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
    return true;
}

void WorldSession::onSaveFinished() {
    if (closing_) return;
    const CommitResult result = save_watcher_.result();
    setSaving(false);

    if (result.success) {
        LOG_F(INFO, "World save finished: path=%s, success=1, deletedChunks=%llu, modifiedChunks=%llu, globalChanges=%llu",
              path().toStdString().c_str(), static_cast<unsigned long long>(save_deleted_chunks_),
              static_cast<unsigned long long>(save_modified_chunks_), static_cast<unsigned long long>(save_global_changes_));
        global_data_.markSaved();
        save_deleted_chunks_ = 0;
        save_modified_chunks_ = 0;
        save_global_changes_ = 0;
        pending_level_dat_.reset();
        pending_global_modifies_.clear();
        refreshDirty();
        emit saved();
        return;
    }

    save_deleted_chunks_ = 0;
    save_modified_chunks_ = 0;
    save_global_changes_ = 0;
    pending_level_dat_.reset();
    pending_global_modifies_.clear();
    refreshDirty();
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
    emit canSaveChanged();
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
    emit canSaveChanged();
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
    switch (open_error_) {
        case OpenError::None:
            return {};
        case OpenError::PathUnavailable:
            return tr("Could not open %1: the world path is not available.").arg(name);
        case OpenError::AccessUnavailable:
            return tr("Could not open %1: this location requires Shizuku access.").arg(name);
        case OpenError::WriteDenied:
            return tr("Could not open %1: the world directory is not writable.").arg(name);
        case OpenError::DatabaseUnavailable:
            return tr("Could not open %1: the world database is locked by another program or unreadable.").arg(name);
    }
    return {};
}

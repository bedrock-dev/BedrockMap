#include "controller/appcontroller.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QPointer>
#include <QRegularExpression>
#include <QUrl>
#include <QtConcurrent>
#include <exception>
#include <memory>
#ifdef Q_OS_ANDROID
#include <QGuiApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

#include "base/appcontext.h"
#include "base/apppaths.h"
#include "base/platform.h"
#include "controller/nbtsession.h"
#include "controller/workspacesession.h"
#include "controller/worldsession.h"
#include "io/documentio.h"
#include "io/vfs.h"
#include "loader/leveloperator.h"
#include "loguru/loguru.hpp"
#include "model/notifications.h"
#include "model/worldlistmodel.h"

namespace {
    QPointer<AppController> applicationController;

#ifdef Q_OS_ANDROID
    void onPermissionStateChanged(JNIEnv*, jclass) {
        auto* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(
            app,
            [] {
                if (applicationController) applicationController->refreshPermissions();
            },
            Qt::QueuedConnection);
    }

#endif

    void initializePermissionListeners() {
#ifdef Q_OS_ANDROID
        QJniEnvironment env;
        if (env.registerNativeMethods("io/github/hhhxiao/bedrockmap/ShizukuPermission",
                                      {{"onStateChanged", "()V", reinterpret_cast<void*>(onPermissionStateChanged)}})) {
            const auto context = QNativeInterface::QAndroidApplication::context();
            QJniObject::callStaticMethod<void>("io/github/hhhxiao/bedrockmap/ShizukuPermission", "initialize",
                                               "(Landroid/content/Context;)V", context.object());
        }
        env.checkAndClearExceptions();
#endif
    }
}  // namespace

AppController::AppController(std::unique_ptr<LogModel> logs, AppContext& context, QObject* parent)
    : QObject(parent),
      logs_(std::move(logs)),
      context_(context),
      settings_(this),
      runtime_settings_(this),
      worlds_(this),
      notifications_(this),
      update_checker_(this),
      sessions_(context, this) {
    if (applicationController) qFatal("Only one AppController can exist");
    if (!logs_) qFatal("AppController requires an initialized log model");
    applicationController = this;
    logs_->setParent(this);
    connect(&update_checker_, &UpdateChecker::updateAvailable, this,
            [this](const QString& version, const QString& notes, const QString& url) {
                finishUpdateCheck();
                emit updateAvailable(version, notes, url);
            });
    connect(&update_checker_, &UpdateChecker::upToDate, this, [this] {
        if (manual_update_check_) notifications_.info(tr("Already up to date."));
        finishUpdateCheck();
    });
    connect(&update_checker_, &UpdateChecker::checkFailed, this, [this](const QString& message) {
        if (manual_update_check_)
            notifications_.error(tr("Unable to check for updates."), {}, message);
        else
            LOG_F(WARNING, "Update check failed: %s", message.toStdString().c_str());
        finishUpdateCheck();
    });
    connect(&world_file_watcher_, &QFutureWatcher<QString>::finished, this, &AppController::finishWorldFileOperation);
    sessions_.setWorldListModel(&worlds_);
    connect(&settings_, &SettingsViewModel::worldSourcesChanged, &worlds_, &WorldListModel::refresh);
    initializePermissionListeners();
    refreshPermissions();
    worlds_.refresh();
    connect(&sessions_, &SessionController::activeSessionChanged, this, &AppController::activeSessionChanged);
    connect(&sessions_, &SessionController::activeIndexChanged, this, &AppController::workspaceIndexChanged);
    connect(&sessions_, &SessionController::closeRequested, this,
            [this](WorkspaceSession* session, int index) { emit sessionCloseRequested(session, index); });
    connect(&sessions_, &SessionController::sessionAboutToClose, this,
            [this](WorkspaceSession* session) { emit sessionAboutToClose(session); });
    connect(&sessions_, &SessionController::sessionAdded, this, [this](WorkspaceSession* session, int) {
        if (auto* nbt = qobject_cast<NbtSession*>(session)) {
            connect(nbt->document(), &NbtDocumentController::saved, this, [this] { notifications_.info(tr("Save successful")); });
        } else if (auto* world = qobject_cast<WorldSession*>(session)) {
            connect(world, &WorldSession::indexFailed, this, [this, world](const QString& error) {
                notifications_.error(tr("Could not build the chunk coordinate index. Opening the world without it."), world->path(), error);
            });
            connect(world, &WorldSession::saved, this, [this] { notifications_.info(tr("Save successful")); });
            connect(world, &WorldSession::saveFailed, this, [this, world](const QString& message) {
                notifications_.error(message.isEmpty() ? tr("Save failed") : message, world->path());
            });
        }
    });
    connect(&sessions_, &SessionController::sessionsChanged, this, [this] {
        if (sessions_.hasSessions()) return;
        setWorkspaceOpen(false);
        setCurrentPage(0);
    });
    connect(&sessions_, &SessionController::warningOccurred, this,
            [this](const QString& message, const QString& detail) { notifications_.warning(message, {}, detail); });
    // A world that is readable but not writable can still be edited as a copy.
    connect(&sessions_, &SessionController::worldNotWritable, this,
            [this](const QString& path) { emit worldCopyRequested(QUrl::fromLocalFile(path)); });
    connect(&sessions_, &SessionController::errorOccurred, this,
            [this](const QString& message, const QString& detail) { notifications_.error(message, {}, detail); });
}
AppController::~AppController() {
    // File workers own only value captures and must finish before shutdown.
    world_file_watcher_.waitForFinished();
}

AppController* AppController::instance() { return applicationController; }

ResourceManager& AppController::resources() const { return context_.resources(); }

void AppController::checkForUpdates(bool manual) {
    if (!manual && !settings_.checkUpdate()) return;
    if (manual) manual_update_check_ = true;
    if (checking_for_updates_) return;
    checking_for_updates_ = true;
    emit checkingForUpdatesChanged();
    update_checker_.checkForUpdates();
}

void AppController::finishUpdateCheck() {
    checking_for_updates_ = false;
    manual_update_check_ = false;
    emit checkingForUpdatesChanged();
}

void AppController::setWorldTask(const QString& title, const QString& detail) {
    if (world_task_title_ == title && world_task_detail_ == detail) return;
    world_task_title_ = title;
    world_task_detail_ = detail;
    emit worldTaskChanged();
}

void AppController::setWorldFileOperation(WorldFileOperation operation) {
    if (world_file_operation_ == operation) return;
    const WorldFileOperation previous = world_file_operation_;
    world_file_operation_ = operation;
    if ((previous == WorldFileOperation::Import) != (operation == WorldFileOperation::Import)) emit importingWorldChanged();
    if ((previous == WorldFileOperation::Delete) != (operation == WorldFileOperation::Delete)) emit deletingWorldChanged();
    if ((previous == WorldFileOperation::Export) != (operation == WorldFileOperation::Export)) emit exportingWorldChanged();
}

void AppController::startWorldFileOperation(WorldFileOperation operation, WorldFileCompletion completion, const QFuture<QString>& future) {
    Q_ASSERT(operation != WorldFileOperation::None);
    Q_ASSERT(completion);
    world_file_completion_ = std::move(completion);
    setWorldFileOperation(operation);
    world_file_watcher_.setFuture(future);
}

void AppController::finishWorldFileOperation() {
    WorldFileCompletion completion = std::move(world_file_completion_);
    world_file_completion_ = {};
    QString error;
    try {
        error = world_file_watcher_.result();
    } catch (const std::exception& exception) {
        error = QString::fromUtf8(exception.what());
    } catch (...) {
        error = tr("The world file operation worker failed.");
    }

    setWorldFileOperation(WorldFileOperation::None);
    if (completion) completion(error);
}

void AppController::setCurrentPage(int page) {
    // Application-level destinations only. World-internal data and tools live
    // inside the active workspace.
    page = qBound(0, page, 3);
    if (current_page_ == page) return;
    current_page_ = page;
    emit currentPageChanged();
}

void AppController::navigateToPage(int page) {
    setCurrentPage(page);
    setWorkspaceOpen(false);
}

bool AppController::allFilesPermission() const { return platform::hasAllFilesPermission(); }

void AppController::requestAllFilesPermission() { platform::requestAllFilesPermission(); }

QString AppController::shizukuPermission() const { return platform::shizukuPermission(); }

void AppController::requestShizukuPermission() { platform::requestShizukuPermission(); }

void AppController::refreshPermissions() {
    const QString currentShizukuPermission = shizukuPermission();
    const bool had_previous_state = permission_state_initialized_;
    const bool shizukuJustGranted =
        last_shizuku_permission_ != QStringLiteral("Granted") && currentShizukuPermission == QStringLiteral("Granted");
    last_shizuku_permission_ = currentShizukuPermission;
    permission_state_initialized_ = true;
    emit permissionsChanged();
    if (had_previous_state && shizukuJustGranted) worlds_.refresh();
}

void AppController::selectWorkspace(int index) {
    if (!sessions_.sessions()->at(index)) return;
    sessions_.setActiveIndex(index);
    setWorkspaceOpen(true);
}
bool AppController::isWorldFolder(const QUrl& url) const {
    if (!url.isLocalFile()) return false;
    const QString target = io::DocumentIo::canonicalLocalPath(url.toLocalFile());
    // A synchronous local check for desktop drag-and-drop. Opening the database,
    // including privileged Android access, runs on the session's open worker.
    return !target.isEmpty() && LevelOperator::isCompleteWorld(target);
}

void AppController::openWorldFolder(const QUrl& url) {
    if (!checkWorldFileOperationIdle()) return;
    if (url.isEmpty()) return;
#ifdef Q_OS_ANDROID
    if (platform::isContentUri(url)) {
        // The picker grant always allows reading the tree through SAF, so a
        // folder that cannot be opened in place can still be copied.
        const QString resolved = io::DocumentIo::resolveNativeDirectory(url);
        if (resolved.isEmpty()) {
            emit worldCopyRequested(url);
            return;
        }
        if (!io::isPrivilegedPath(resolved)) {
            openWorld(resolved);
            return;
        }
        // Shizuku is never available on the GUI thread; decide on a worker.
        QtConcurrent::run([resolved] { return io::localAccess(resolved); }).then(this, [this, url, resolved](io::LocalAccess access) {
            if (access == io::LocalAccess::Privileged)
                openWorld(resolved);
            else
                emit worldCopyRequested(url);
        });
        return;
    }
#endif
    if (!url.isLocalFile()) {
        notifications_.error(tr("Import failed"));
        return;
    }
    openWorld(url.toLocalFile());
}

void AppController::openWorld(const QString& path, const QString& title) {
    if (!checkWorldFileOperationIdle()) return;
    const QString target = io::DocumentIo::canonicalLocalPath(path);
    if (target.isEmpty()) {
        openWorldSession(path, title);
        return;
    }
    // Check write access before a workspace exists, so a read-only world goes
    // straight to the copy prompt instead of showing a progress bar or
    // switching to another open world first. Privileged access may block.
    pending_world_open_path_ = target;
    QtConcurrent::run([target] { return LevelOperator::isWriteDenied(target); }).then(this, [this, target, title](bool denied) {
        if (pending_world_open_path_ != target) return;
        pending_world_open_path_.clear();
        if (!checkWorldFileOperationIdle()) return;
        if (denied)
            emit worldCopyRequested(QUrl::fromLocalFile(target));
        else
            openWorldSession(target, title);
    });
}

void AppController::openWorldSession(const QString& path, const QString& title) {
    if (!checkWorldFileOperationIdle()) return;
    if (auto* session = sessions_.openWorld(path, title)) {
        if (auto* world = qobject_cast<WorldSession*>(session)) world->ensureTerrainData();
        setWorkspaceOpen(true);
    }
}

void AppController::openDataManager(const QString& path, const QString& title) {
    if (sessions_.openDataManager(path, title)) setWorkspaceOpen(true);
}

void AppController::copyWorldToInternal(const QUrl& url) { importWorldToInternal(url, false); }

bool AppController::saveImage(const QUrl& destination, const QImage& image) {
    if (destination.isEmpty() || image.isNull()) return false;
    return io::DocumentIo::writePng(destination, image).isEmpty();
}

void AppController::openMcworldFile(const QUrl& url) { importWorldToInternal(url, true); }

bool AppController::checkWorldFileOperationIdle() {
    if (world_file_operation_ == WorldFileOperation::None) return true;
    const QString operation = world_file_operation_ == WorldFileOperation::Import   ? tr("world import")
                              : world_file_operation_ == WorldFileOperation::Delete ? tr("world deletion")
                                                                                    : tr("world export");
    notifications_.warning(tr("Wait for the current %1 to finish.").arg(operation));
    return false;
}

bool AppController::hasOpenSessionInWorld(const QString& path) {
#ifdef Q_OS_WIN
    constexpr auto caseSensitivity = Qt::CaseInsensitive;
#else
    constexpr auto caseSensitivity = Qt::CaseSensitive;
#endif
    for (int i = 0; i < sessions_.sessions()->count(); ++i) {
        const auto* session = sessions_.sessions()->at(i);
        const QString openPath = io::DocumentIo::canonicalLocalPath(session->path());
        if (openPath.compare(path, caseSensitivity) == 0 || openPath.startsWith(path + QLatin1Char('/'), caseSensitivity)) return true;
    }
    return false;
}

void AppController::deleteWorld(const QString& path) {
    if (!checkWorldFileOperationIdle()) return;
    const QString target = io::DocumentIo::canonicalLocalPath(path);
    if (!LevelOperator::isInternalWorld(target)) {
        notifications_.error(tr("Only worlds in the app's internal storage can be deleted."));
        return;
    }
    if (hasOpenSessionInWorld(target)) {
        notifications_.warning(tr("Close the world and any files inside it before deleting it."));
        return;
    }

    startWorldFileOperation(
        WorldFileOperation::Delete,
        [this](const QString& error) {
            // Refresh also prunes deleted directories from recent-world history.
            // Refresh on failure too, because a partial deletion may invalidate it.
            worlds_.refresh();
            if (error.isEmpty())
                notifications_.info(tr("World deleted."));
            else
                notifications_.error(tr("World deletion failed."), {}, error);
        },
        QtConcurrent::run([target] { return LevelOperator::deleteInternalWorld(target); }));
    notifications_.info(tr("Deleting world..."));
}

void AppController::exportWorld(const QString& path, const QUrl& destination) {
    if (!checkWorldFileOperationIdle()) return;
    const QString source = io::DocumentIo::canonicalLocalPath(path);
    if (source.isEmpty() || destination.isEmpty()) {
        notifications_.error(tr("Export failed"));
        return;
    }
    QUrl target = destination;
    if (target.isLocalFile()) {
        QString targetPath = io::DocumentIo::canonicalLocalPath(target.toLocalFile());
        if (targetPath.isEmpty()) {
            notifications_.error(tr("Export failed"));
            return;
        }
        if (QFileInfo(targetPath).suffix().isEmpty()) targetPath += QStringLiteral(".mcworld");
        target = QUrl::fromLocalFile(targetPath);
    }
    startWorldExport(source, target, WorldExportKind::Mcworld, false);
}

QString AppController::exportFolderState(const QUrl& destination) const {
    QUrl localDestination = destination;
    if (platform::isContentUri(destination)) {
        const QString path = io::DocumentIo::resolveNativeDirectory(destination);
        if (path.isEmpty()) return QStringLiteral("unavailable");
        localDestination = QUrl::fromLocalFile(path);
    }
    const auto entries = io::DocumentIo::list(localDestination);
    if (!entries.ok()) return QStringLiteral("unavailable");
    return entries.names.isEmpty() ? QStringLiteral("empty") : QStringLiteral("nonempty");
}

void AppController::exportWorldFolder(const QString& path, const QUrl& destination) {
    if (!checkWorldFileOperationIdle()) return;
    const QString source = io::DocumentIo::canonicalLocalPath(path);
    if (source.isEmpty() || destination.isEmpty()) {
        notifications_.error(tr("Export failed"), {}, tr("No export destination was provided."));
        return;
    }
    startWorldExport(source, destination, WorldExportKind::Folder, false);
}

void AppController::exportAndOpenWorld(const QString& path, const QString& title) {
    if (!checkWorldFileOperationIdle()) return;
    const QString source = io::DocumentIo::canonicalLocalPath(path);
    if (source.isEmpty()) {
        notifications_.error(tr("Export failed"));
        return;
    }

    const QString export_root = QDir(app_paths::cacheDirectory()).filePath(QStringLiteral("world_exports"));
    const QUrl export_root_url = QUrl::fromLocalFile(export_root);
    if (const QString error = io::DocumentIo::makeDirectory(export_root_url); !error.isEmpty()) {
        notifications_.error(tr("Export failed"), {}, tr("Could not create the temporary export directory."));
        return;
    }
    const qint64 expires_before = QDateTime::currentDateTime().addDays(-1).toSecsSinceEpoch();
    const auto cached_exports = io::DocumentIo::list(export_root_url);
    if (cached_exports.ok()) {
        for (const QString& name : cached_exports.names) {
            if (!name.endsWith(QStringLiteral(".mcworld"), Qt::CaseInsensitive)) continue;
            const QUrl file_url = QUrl::fromLocalFile(QDir(export_root).filePath(name));
            const auto info = io::DocumentIo::stat(file_url);
            if (info.ok() && info.info.exists && info.info.modified < expires_before) static_cast<void>(io::DocumentIo::remove(file_url));
        }
    }

    QString export_name = title.trimmed();
    export_name.replace(QRegularExpression(QStringLiteral("[<>:\"/\\\\|?*\\x{0000}-\\x{001f}]")), QStringLiteral("_"));
    while (!export_name.isEmpty() && (export_name.endsWith(QLatin1Char('.')) || export_name.endsWith(QLatin1Char(' '))))
        export_name.chop(1);
    if (export_name.isEmpty()) export_name = QStringLiteral("world");
    export_name = export_name.left(96);
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
    const QUrl target =
        QUrl::fromLocalFile(QDir(export_root).filePath(export_name + QLatin1Char('-') + timestamp + QStringLiteral(".mcworld")));
    startWorldExport(source, target, WorldExportKind::Mcworld, true);
}

void AppController::startWorldExport(const QString& source, const QUrl& target, WorldExportKind kind, bool open_after_export) {
    if (hasOpenSessionInWorld(source)) {
        notifications_.warning(tr("Close the world and any files inside it before exporting it."));
        return;
    }

    const QString export_name = QFileInfo(source).fileName();
    setWorldTask(tr("Exporting world"), export_name);
    startWorldFileOperation(
        WorldFileOperation::Export,
        [this, export_name, target, open_after_export](const QString& error) {
            if (!error.isEmpty()) {
                notifications_.error(tr("Export failed"), export_name, error);
                return;
            }
            notifications_.info(tr("Export successful"));
            if (!open_after_export) return;
            const QString launch_error = platform::openExportedWorld(target, tr("Open exported world"));
            if (!launch_error.isEmpty()) notifications_.error(tr("Could not open the exported world"), target.toLocalFile(), launch_error);
        },
        QtConcurrent::run([source, target, kind] {
            return kind == WorldExportKind::Folder ? LevelOperator::exportFolder(source, target)
                                                   : LevelOperator::exportMcworld(source, target);
        }));
}

void AppController::openFile(const QUrl& url) {
    const QString fileName = io::DocumentIo::displayName(url);
    const QString suffix = QFileInfo(fileName).suffix();
    if (suffix.compare(QStringLiteral("mcworld"), Qt::CaseInsensitive) == 0)
        openMcworldFile(url);
    else if (io::DocumentIo::hasZipSignature(url))
        openMcworldFile(url);
    else if (suffix.compare(QStringLiteral("mcstructure"), Qt::CaseInsensitive) == 0)
        openMcstructureFile(url);
    else
        openNbtFile(url);
}

void AppController::importWorldToInternal(const QUrl& url, bool archive) {
    if (!checkWorldFileOperationIdle()) return;

    const QString import_name = io::DocumentIo::displayName(url);
    if (url.isEmpty()) {
        notifications_.error(tr("Import failed"), {}, tr("No source file was provided."));
        return;
    }
    const QString source = io::DocumentIo::identifier(url);
    if (source.isEmpty()) {
        notifications_.error(tr("Import failed"), import_name, tr("The selected file location could not be identified."));
        return;
    }

    const QString target = LevelOperator::targetForSource(source, import_name);
    if (target.isEmpty()) {
        notifications_.error(tr("Import failed"), import_name, tr("Could not create a destination path for the imported world."));
        return;
    }
    if (LevelOperator::isCompleteWorld(target)) {
        openWorld(target);
        return;
    }

    setWorldTask(archive ? tr("Extracting world archive") : tr("Copying world"), import_name);
    startWorldFileOperation(
        WorldFileOperation::Import,
        [this, target, import_name](const QString& error) {
            if (!error.isEmpty()) {
                notifications_.error(tr("Import failed"), import_name, error);
                return;
            }
            notifications_.info(tr("Import successful"));
            openWorld(target);
        },
        QtConcurrent::run([url, target, archive] {
            return archive ? LevelOperator::extractToInternal(url, target) : LevelOperator::copyToInternal(url, target);
        }));
}

void AppController::openMcstructureFile(const QUrl& url) {
    if (!checkWorldFileOperationIdle()) return;
    if (sessions_.openMcstructureFile(url)) setWorkspaceOpen(true);
}

void AppController::openNbtFile(const QUrl& url) {
    if (!checkWorldFileOperationIdle()) return;
    if (sessions_.openNbtFile(url)) setWorkspaceOpen(true);
}

void AppController::newNbtDocument() {
    if (sessions_.newNbtDocument()) setWorkspaceOpen(true);
}

void AppController::closeSession(int index) { sessions_.closeSession(index); }

void AppController::discardSession(int index) { sessions_.discardSession(index); }

void AppController::discardSessionObject(QObject* session) {
    if (auto* workspace = qobject_cast<WorkspaceSession*>(session)) sessions_.discardSession(workspace);
}

void AppController::revealPath(const QString& path) {
    if (!platform::revealInFileManager(path)) notifications_.warning(tr("Could not open the containing folder."), {}, path);
}

bool AppController::requestCloseFirstDirtySession() {
    auto* session = sessions_.firstDirtySession();
    if (!session) return false;
    sessions_.closeSession(session);
    return true;
}

void AppController::openUserDataDirectory() {
    const QString path = app_paths::dataDirectory();
    if (!platform::openDirectory(path)) notifications_.warning(tr("Could not open the user data directory."), {}, path);
}

void AppController::setWorkspaceOpen(bool open) {
    if (workspace_open_ == open) return;
    workspace_open_ = open;
    emit workspaceOpenChanged();
    sessions_.setActive(open);
}

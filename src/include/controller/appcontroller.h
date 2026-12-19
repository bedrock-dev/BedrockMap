#ifndef BEDROCKMAP_APPCONTROLLER_H
#define BEDROCKMAP_APPCONTROLLER_H

#include <QFutureWatcher>
#include <QImage>
#include <QObject>
#include <QString>
#include <QUrl>
#include <functional>
#include <memory>

#ifndef Q_OS_WASM
#include "base/updatechecker.h"
#endif
#include "controller/runtimesettings.h"
#include "controller/sessioncontroller.h"
#include "controller/settingsviewmodel.h"
#include "model/logmodel.h"
#include "model/notifications.h"
#include "model/worldlistmodel.h"

class ResourceManager;
class AppContext;

/// Application services and workspace operations. Session ownership and
/// lifecycle live in SessionController; UI objects remain in the frontend.
class AppController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(SettingsViewModel* settings READ settings CONSTANT)
    Q_PROPERTY(RuntimeSettings* runtimeSettings READ runtimeSettings CONSTANT)
    Q_PROPERTY(WorldListModel* worlds READ worlds CONSTANT)
    Q_PROPERTY(NotificationCenter* notifications READ notifications CONSTANT)
    Q_PROPERTY(LogModel* logs READ logs CONSTANT)
    Q_PROPERTY(int currentPage READ currentPage WRITE setCurrentPage NOTIFY currentPageChanged)
    Q_PROPERTY(bool workspaceOpen READ workspaceOpen NOTIFY workspaceOpenChanged)
    Q_PROPERTY(int workspaceIndex READ workspaceIndex NOTIFY workspaceIndexChanged)
    Q_PROPERTY(WorkspaceSessionModel* openSessions READ openSessions CONSTANT)
    Q_PROPERTY(QObject* activeSession READ activeSession NOTIFY activeSessionChanged)
    Q_PROPERTY(bool importingWorld READ importingWorld NOTIFY importingWorldChanged)
    Q_PROPERTY(QString worldTaskTitle READ worldTaskTitle NOTIFY worldTaskChanged)
    Q_PROPERTY(QString worldTaskDetail READ worldTaskDetail NOTIFY worldTaskChanged)
    Q_PROPERTY(bool deletingWorld READ deletingWorld NOTIFY deletingWorldChanged)
    Q_PROPERTY(bool exportingWorld READ exportingWorld NOTIFY exportingWorldChanged)
    Q_PROPERTY(bool checkingForUpdates READ checkingForUpdates NOTIFY checkingForUpdatesChanged)
    Q_PROPERTY(bool allFilesPermission READ allFilesPermission NOTIFY permissionsChanged)
    Q_PROPERTY(QString shizukuPermission READ shizukuPermission NOTIFY permissionsChanged)

   public:
    explicit AppController(std::unique_ptr<LogModel> logs, AppContext& context, QObject* parent = nullptr);
    ~AppController() override;

    [[nodiscard]] static AppController* instance();
    [[nodiscard]] ResourceManager& resources() const;
    [[nodiscard]] SettingsViewModel* settings() { return &settings_; }
    [[nodiscard]] RuntimeSettings* runtimeSettings() { return &runtime_settings_; }
    [[nodiscard]] WorldListModel* worlds() { return &worlds_; }
    [[nodiscard]] NotificationCenter* notifications() { return &notifications_; }
    [[nodiscard]] LogModel* logs() const { return logs_.get(); }

    [[nodiscard]] int currentPage() const { return current_page_; }
    [[nodiscard]] bool workspaceOpen() const { return workspace_open_; }
    [[nodiscard]] int workspaceIndex() const { return sessions_.activeIndex(); }
    [[nodiscard]] WorkspaceSessionModel* openSessions() { return sessions_.sessions(); }
    [[nodiscard]] QObject* activeSession() const { return sessions_.activeSession(); }
    [[nodiscard]] bool importingWorld() const { return world_file_operation_ == WorldFileOperation::Import; }
    [[nodiscard]] QString worldTaskTitle() const { return world_task_title_; }
    [[nodiscard]] QString worldTaskDetail() const { return world_task_detail_; }
    [[nodiscard]] bool deletingWorld() const { return world_file_operation_ == WorldFileOperation::Delete; }
    [[nodiscard]] bool exportingWorld() const { return world_file_operation_ == WorldFileOperation::Export; }
    [[nodiscard]] bool checkingForUpdates() const { return checking_for_updates_; }
    [[nodiscard]] bool allFilesPermission() const;
    Q_INVOKABLE void requestAllFilesPermission();
    [[nodiscard]] QString shizukuPermission() const;
    Q_INVOKABLE void requestShizukuPermission();
    Q_INVOKABLE void refreshPermissions();

    void setCurrentPage(int page);
    Q_INVOKABLE void navigateToPage(int page);
    Q_INVOKABLE void selectWorkspace(int index);
    Q_INVOKABLE void openWorld(const QString& path, const QString& title = {});
    Q_INVOKABLE void openDataManager(const QString& path, const QString& title = {});
    Q_INVOKABLE void openWorldFolder(const QUrl& url);
    /// Copies a world to the app's internal directory and opens it.
    Q_INVOKABLE void copyWorldToInternal(const QUrl& url);
    Q_INVOKABLE bool saveImage(const QUrl& destination, const QImage& image);
    Q_INVOKABLE void openMcworldFile(const QUrl& url);
    /// Called after the frontend confirms permanent deletion of an internal world.
    Q_INVOKABLE void deleteWorld(const QString& path);
    Q_INVOKABLE void exportWorld(const QString& path, const QUrl& destination);
    Q_INVOKABLE QString exportFolderState(const QUrl& destination) const;
    Q_INVOKABLE void exportWorldFolder(const QString& path, const QUrl& destination);
    /// Exports to app cache and opens Android's application chooser.
    Q_INVOKABLE void exportAndOpenWorld(const QString& path, const QString& title);
    /// Dispatches a standalone file to world import, structure preview or NBT.
    Q_INVOKABLE void openFile(const QUrl& url);
    Q_INVOKABLE void openMcstructureFile(const QUrl& url);
    Q_INVOKABLE void openNbtFile(const QUrl& url);
    Q_INVOKABLE void newNbtDocument();
    Q_INVOKABLE void closeSession(int index);
    Q_INVOKABLE void discardSession(int index);
    Q_INVOKABLE void discardSessionObject(QObject* session);
    Q_INVOKABLE void revealPath(const QString& path);
    /// Close the first dirty session and prompt through sessionCloseRequested().
    /// Returns false when no dirty session remains.
    [[nodiscard]] Q_INVOKABLE bool requestCloseFirstDirtySession();
    Q_INVOKABLE void openUserDataDirectory();
    Q_INVOKABLE void checkForUpdates(bool manual = false);

    [[nodiscard]] Q_INVOKABLE bool isWorldFolder(const QUrl& url) const;
    [[nodiscard]] Q_INVOKABLE int firstDirtySessionIndex() const { return sessions_.firstDirtyIndex(); }

   signals:
    void currentPageChanged();
    void workspaceOpenChanged();
    void workspaceIndexChanged();
    void activeSessionChanged();
    void importingWorldChanged();
    void worldTaskChanged();
    void deletingWorldChanged();
    void exportingWorldChanged();
    void checkingForUpdatesChanged();
    void permissionsChanged();
    /// A picked folder cannot be opened in place but can be copied through SAF.
    void worldCopyRequested(const QUrl& url);
    void sessionCloseRequested(QObject* session, int index);
    void sessionAboutToClose(QObject* session);
    void updateAvailable(const QString& newVersion, const QString& releaseNotes, const QString& htmlUrl);

   private:
    enum class WorldFileOperation { None, Import, Delete, Export };
    enum class WorldExportKind { Mcworld, Folder };
    using WorldFileCompletion = std::function<void(const QString&)>;

#ifndef Q_OS_WASM
    void finishUpdateCheck();
#endif
    void setWorkspaceOpen(bool open);
    void setWorldTask(const QString& title, const QString& detail);
    void setWorldFileOperation(WorldFileOperation operation);
    void startWorldFileOperation(WorldFileOperation operation, WorldFileCompletion completion, const QFuture<QString>& future);
    void finishWorldFileOperation();
    void importWorldToInternal(const QUrl& url, bool archive);
    void startWorldExport(const QString& source, const QUrl& target, WorldExportKind kind, bool open_after_export);
    [[nodiscard]] bool checkWorldFileOperationIdle();
    void openWorldSession(const QString& path, const QString& title);
    [[nodiscard]] bool hasOpenSessionInWorld(const QString& path);

    // Destroy sessions before their services, and logging last.
    std::unique_ptr<LogModel> logs_;
    AppContext& context_;
    SettingsViewModel settings_;
    RuntimeSettings runtime_settings_;
    WorldListModel worlds_;
    NotificationCenter notifications_;
    bool checking_for_updates_{false};
#ifndef Q_OS_WASM
    UpdateChecker update_checker_;
    bool manual_update_check_{false};
#endif
    int current_page_{0};
    bool workspace_open_{false};
    QString last_shizuku_permission_;
    bool permission_state_initialized_{false};
    QString pending_world_open_path_;
    SessionController sessions_;
    QString world_task_title_;
    QString world_task_detail_;
    QFutureWatcher<QString> world_file_watcher_;
    WorldFileOperation world_file_operation_{WorldFileOperation::None};
    WorldFileCompletion world_file_completion_;
};

#endif  // BEDROCKMAP_APPCONTROLLER_H

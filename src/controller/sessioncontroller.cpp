#include "controller/sessioncontroller.h"

#include <QFileInfo>
#include <QTimer>
#include <QUrl>
#include <algorithm>

#include "base/appcontext.h"
#include "controller/datamanagersession.h"
#include "controller/mcstructuresession.h"
#include "controller/nbtsession.h"
#include "io/documentio.h"
#include "model/worldlistmodel.h"

WorkspaceSessionModel::WorkspaceSessionModel(QObject* parent) : QAbstractListModel(parent) {}

int WorkspaceSessionModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : count(); }

QVariant WorkspaceSessionModel::data(const QModelIndex& index, int role) const {
    auto* session = at(index.row());
    if (!session) return {};
    switch (role) {
        case Qt::DisplayRole:
        case TitleRole:
            return session->title();
        case PathRole:
            return session->path();
        case SessionIndexRole:
            return index.row();
        case SessionRole:
            return QVariant::fromValue<QObject*>(session);
        case DirtyRole:
            return session->isDirty();
        case KindRole:
            return session->kind();
        default:
            return {};
    }
}

QHash<int, QByteArray> WorkspaceSessionModel::roleNames() const {
    return {{PathRole, "path"},       {TitleRole, "title"}, {SessionIndexRole, "sessionIndex"},
            {SessionRole, "session"}, {DirtyRole, "dirty"}, {KindRole, "kind"}};
}

int WorkspaceSessionModel::addSession(std::unique_ptr<WorkspaceSession> owner) {
    auto* session = owner.get();
    if (!session) return -1;
    const int row = count();
    connect(session, &WorkspaceSession::titleChanged, this, [this, session] {
        const int row = indexOf(session);
        if (row >= 0) emit dataChanged(index(row), index(row), {TitleRole});
    });
    connect(session, &WorkspaceSession::dirtyChanged, this, [this, session] {
        const int row = indexOf(session);
        if (row >= 0) emit dataChanged(index(row), index(row), {DirtyRole});
    });
    connect(session, &WorkspaceSession::pathChanged, this, [this, session] {
        const int row = indexOf(session);
        if (row >= 0) emit dataChanged(index(row), index(row), {PathRole});
    });
    beginInsertRows({}, row, row);
    sessions_.push_back(std::move(owner));
    endInsertRows();
    emit countChanged();
    return row;
}

std::unique_ptr<WorkspaceSession> WorkspaceSessionModel::takeSession(int index) {
    if (!at(index)) return {};
    disconnect(at(index), nullptr, this, nullptr);
    beginRemoveRows({}, index, index);
    auto owner = std::move(sessions_[index]);
    sessions_.erase(sessions_.begin() + index);
    endRemoveRows();
    // Shifted rows keep their delegates, so refresh the row-dependent role.
    if (index < count()) emit dataChanged(this->index(index), this->index(count() - 1), {SessionIndexRole});
    emit countChanged();
    return owner;
}

WorkspaceSession* WorkspaceSessionModel::at(int index) const { return index >= 0 && index < count() ? sessions_[index].get() : nullptr; }

int WorkspaceSessionModel::indexOf(WorkspaceSession* session) const {
    for (int i = 0; i < count(); ++i)
        if (at(i) == session) return i;
    return -1;
}

SessionController::SessionController(AppContext& context, QObject* parent) : QObject(parent), open_sessions_(this), context_(context) {}

SessionController::~SessionController() {
    // The event loop may already be stopped at application shutdown.
    for (auto it = closing_.begin(); it != closing_.end(); ++it) {
        it.value()->waitForFinished();
        it.key()->close();
    }
    for (int i = 0; i < open_sessions_.count(); ++i) open_sessions_.at(i)->close();
}

WorkspaceSession* SessionController::activeSession() const { return open_sessions_.at(active_index_); }

int SessionController::firstDirtyIndex() const {
    for (int i = 0; i < open_sessions_.count(); ++i) {
        const auto* session = open_sessions_.at(i);
        if (session && session->isDirty()) return i;
    }
    return -1;
}

WorkspaceSession* SessionController::firstDirtySession() const {
    const int index = firstDirtyIndex();
    return index >= 0 ? open_sessions_.at(index) : nullptr;
}

WorkspaceSession* SessionController::activateExisting(const QString& kind, const QString& path) {
    for (int i = 0; i < open_sessions_.count(); ++i) {
        auto* session = open_sessions_.at(i);
        if (session && session->kind() == kind && session->path() == path) {
            setActiveIndex(i);
            return session;
        }
    }
    return nullptr;
}

bool SessionController::isClosingWorld(const QString& path) const {
    for (auto* session : closing_.keys()) {
        if (session->path() == path) return true;
    }
    return false;
}

bool SessionController::databaseAvailable(const QString& path) {
    if (isClosingWorld(path)) {
        emit warningOccurred(tr("The world is still closing. Try again shortly."), path);
        return false;
    }
    for (int i = 0; i < open_sessions_.count(); ++i) {
        const auto* session = open_sessions_.at(i);
        if (session->path() == path && (qobject_cast<const WorldSession*>(session) || qobject_cast<const DataManagerSession*>(session))) {
            emit warningOccurred(tr("Close the other tab for this world first."), path);
            return false;
        }
    }
    return true;
}

WorkspaceSession* SessionController::openWorld(const QString& path, const QString& title) {
    const QString target = io::canonicalLocalPath(path);
    if (target.isEmpty()) {
        emit warningOccurred(tr("World path is not available."), {});
        return nullptr;
    }

    if (auto* existing = activateExisting(QStringLiteral("world"), target)) return existing;
    if (!databaseAvailable(target)) return nullptr;

    auto session = std::make_unique<WorldSession>(target, title, context_, this);
    auto* session_ptr = session.get();
    connect(session_ptr, &WorldSession::opened, this, [this, session_ptr] {
        if (world_model_) world_model_->recordRecentWorld(session_ptr->path());
    });
    connect(session_ptr, &WorldSession::stateChanged, this, [this, session_ptr] {
        if (!session_ptr->failed()) return;
        // Finish state notifications before removing the failed workspace.
        QTimer::singleShot(0, session_ptr, [this, session_ptr] {
            const int row = open_sessions_.indexOf(session_ptr);
            if (row < 0 || !session_ptr->failed()) return;
            const QString path = session_ptr->path();
            const bool notWritable = session_ptr->openError() == WorldSession::OpenError::WriteDenied;
            const QString message = session_ptr->errorMessage();
            removeSessionAt(row);
            if (notWritable)
                emit worldNotWritable(path);
            else
                emit errorOccurred(message, path);
        });
    });

    appendSession(std::move(session));
    session_ptr->open();
    return session_ptr;
}

WorkspaceSession* SessionController::openDataManager(const QString& path, const QString& title) {
    const QString target = io::canonicalLocalPath(path);
    if (target.isEmpty()) {
        emit warningOccurred(tr("World path is not available."), {});
        return nullptr;
    }
    if (auto* existing = activateExisting(QStringLiteral("dataManager"), target)) return existing;
    if (!databaseAvailable(target)) return nullptr;

    const QString world_title = title.isEmpty() ? QFileInfo(target).fileName() : title;
    auto session = std::make_unique<DataManagerSession>(target, tr("Data management: %1").arg(world_title), this);
    auto* session_ptr = session.get();
    appendSession(std::move(session));
    session_ptr->open();
    return session_ptr;
}

WorkspaceSession* SessionController::openMcstructureFile(const QUrl& url) {
    if (url.isEmpty()) return nullptr;
    const QString path = io::DocumentIo::identifier(url);
    if (auto* existing = activateExisting(QStringLiteral("mcstructure"), path)) return existing;
    auto session = std::make_unique<McstructureSession>(url, io::fileSystem().displayName(url), context_, this);
    auto* sessionPtr = session.get();
    connect(sessionPtr->controller(), &BlockVolumeController::loadFailed, this,
            [this, path](const QString& error) { emit errorOccurred(error, path); });
    appendSession(std::move(session));
    sessionPtr->open();
    return sessionPtr;
}

WorkspaceSession* SessionController::openNbtFile(const QUrl& url) {
    if (url.isEmpty()) return nullptr;
    // Provider display names can carry an extension even when the URI itself
    // only contains a document ID. Keep the original URI for file access.
    const QString fileName = io::fileSystem().displayName(url);
    if (QFileInfo(fileName).suffix().compare(QStringLiteral("mcstructure"), Qt::CaseInsensitive) == 0) return openMcstructureFile(url);
    const QString path = io::DocumentIo::identifier(url);
    if (auto* existing = activateExisting(QStringLiteral("nbt"), path)) return existing;

    auto session = std::make_unique<NbtSession>(path, fileName, &context_.binaryClipboard(), this);
    auto* session_ptr = session.get();
    if (!session_ptr->loadFile(url)) {
        emit errorOccurred(session_ptr->document()->lastError(), path);
        return nullptr;
    }
    appendSession(std::move(session));
    return session_ptr;
}

WorkspaceSession* SessionController::newNbtDocument() {
    auto session = std::make_unique<NbtSession>(QString(), QStringLiteral("Untitled"), &context_.binaryClipboard(), this);
    auto* session_ptr = session.get();
    session_ptr->createNew();
    appendSession(std::move(session));
    return session_ptr;
}

int SessionController::appendSession(std::unique_ptr<WorkspaceSession> session) {
    auto* session_ptr = session.get();
    const int row = open_sessions_.addSession(std::move(session));
    setActiveIndex(row);
    if (row == 0) emit activeSessionChanged();
    emit sessionsChanged();
    emit sessionAdded(session_ptr, row);
    return row;
}

void SessionController::setActiveIndex(int index) {
    const int count = open_sessions_.count();
    if (count == 0) return;
    const int bounded = std::clamp(index, 0, count - 1);
    if (active_index_ != bounded) {
        active_index_ = bounded;
        emit activeIndexChanged();
        emit activeSessionChanged();
    }
    updateSessionActivation();
}

void SessionController::setActive(bool active) {
    if (active_ == active) return;
    active_ = active;
    updateSessionActivation();
}

void SessionController::closeSession(int index) {
    auto* session = open_sessions_.at(index);
    if (!session) return;
    if (session->isDirty()) {
        emit closeRequested(session, index);
        return;
    }
    removeSessionAt(index);
}

void SessionController::closeSession(WorkspaceSession* session) { closeSession(open_sessions_.indexOf(session)); }

void SessionController::discardSession(int index) { removeSessionAt(index); }

void SessionController::discardSession(WorkspaceSession* session) { removeSessionAt(open_sessions_.indexOf(session)); }

void SessionController::updateSessionActivation() {
    for (int i = 0; i < open_sessions_.count(); ++i) {
        if (auto* session = open_sessions_.at(i)) session->setActive(active_ && i == active_index_);
    }
}

void SessionController::removeSessionAt(int index) {
    auto* session = open_sessions_.at(index);
    if (!session) return;
    auto* previous_active = activeSession();
    session->setActive(false);
    // Cached pages must detach while their controllers and models still exist.
    emit sessionAboutToClose(session);
    auto owner = open_sessions_.takeSession(index);
    // All sessions have this controller as their QObject parent until deferred deletion.
    owner.release();
    auto pending = session->prepareClose();
    if (!pending.isFinished()) {
        auto* watcher = new QFutureWatcher<void>(session);
        closing_.insert(session, watcher);
        connect(watcher, &QFutureWatcherBase::finished, this, [this, session] {
            session->close();
            closing_.remove(session);
            session->deleteLater();
        });
        watcher->setFuture(pending);
    } else {
        session->close();
        session->deleteLater();
    }

    int next = 0;
    if (open_sessions_.count() > 0) {
        next = active_index_;
        if (index < next)
            --next;
        else if (index == next)
            next = std::min(index, open_sessions_.count() - 1);
        next = std::clamp(next, 0, open_sessions_.count() - 1);
    }
    if (next != active_index_) {
        active_index_ = next;
        emit activeIndexChanged();
    }
    // Replacing a tab at the same index still changes the session identity.
    if (activeSession() != previous_active) emit activeSessionChanged();
    updateSessionActivation();
    emit sessionsChanged();
}

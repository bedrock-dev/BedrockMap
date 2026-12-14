#include "controller/nbtsession.h"

#include <utility>

NbtSession::NbtSession(QString path, QString title, BinaryClipboard* clipboard, QObject* parent)
    : WorkspaceSession(QStringLiteral("nbt"), std::move(path), std::move(title), parent), document_(new NbtDocumentController(this)) {
    document_->setClipboard(clipboard);
    connect(document_, &NbtDocumentController::saved, this, &WorkspaceSession::saved);
    connect(document_, &NbtDocumentController::dirtyChanged, this, [this] { setDirty(document_->dirty()); });
    connect(document_, &NbtDocumentController::documentTitleChanged, this, [this] { syncFromDocument(); });
    connect(document_, &NbtDocumentController::filePathChanged, this, [this] { syncFromDocument(); });
    connect(document_, &NbtDocumentController::itemsChanged, this, &NbtSession::titleBarActionsChanged);
    connect(document_, &NbtDocumentController::documentOpenChanged, this, &NbtSession::titleBarActionsChanged);
    connect(document_, &NbtDocumentController::readOnlyChanged, this, &NbtSession::titleBarActionsChanged);
}

void NbtSession::syncFromDocument() {
    setPath(document_->filePath());
    setTitle(document_->documentTitle());
    setDirty(document_->dirty());
}

WorkspaceSession::SaveResult NbtSession::requestSave(const QUrl& destination) {
    if (!titleBarSaveEnabled()) return SaveResult::Failed;
    if (destination.isEmpty() && document_->requiresSaveAs()) return SaveResult::RequiresSaveAs;
    if (destination.isEmpty() ? document_->save() : document_->saveAs(destination)) return SaveResult::Completed;
    emit saveFailed(document_->lastError());
    return SaveResult::Failed;
}

bool NbtSession::titleBarSaveVisible() const { return document_ && document_->hasDocument(); }

bool NbtSession::titleBarSaveEnabled() const { return document_ && document_->hasDocument() && !document_->readOnly(); }

bool NbtSession::loadFile(const QUrl& url) {
    if (!document_->loadFile(url)) return false;
    setPath(document_->filePath());
    setTitle(document_->documentTitle());
    setDirty(document_->dirty());
    return true;
}

void NbtSession::createNew() {
    document_->createNew();
    syncFromDocument();
}

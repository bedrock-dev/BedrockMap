#include "controller/nbtrecordfiltermodel.h"

#include <utility>

#include "controller/nbtdocumentcontroller.h"

NbtRecordFilterModel::NbtRecordFilterModel(QObject* parent) : RecordFilterModel(parent) {}

void NbtRecordFilterModel::setDocument(NbtDocumentController* document) {
    if (document_ == document) return;
    if (document_) disconnect(document_, nullptr, this, nullptr);
    document_ = document;
    if (document_) {
        connect(document_, &NbtDocumentController::itemsChanged, this, [this] { rebuildSourceEntries(); });
        connect(document_, &NbtDocumentController::currentIndexChanged, this,
                [this] { setCurrentSourceIndex(document_ ? document_->currentIndex() : -1); });
    }
    emit documentChanged();
    rebuildSourceEntries();
}

void NbtRecordFilterModel::rebuildSourceEntries() {
    QVector<SourceEntry> entries;
    if (document_) {
        entries.reserve(document_->rootCount());
        for (int index = 0; index < document_->rootCount(); ++index) {
            NbtItemPresentation presentation = document_->itemPresentation(index);
            entries.push_back(makeEntry(std::move(presentation.label), std::move(presentation.icon)));
        }
    }
    setSourceEntries(std::move(entries));
    setCurrentSourceIndex(document_ ? document_->currentIndex() : -1);
}

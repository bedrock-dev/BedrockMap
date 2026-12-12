#ifndef BEDROCKMAP_NBTRECORDFILTERMODEL_H
#define BEDROCKMAP_NBTRECORDFILTERMODEL_H

#include <QPointer>

#include "controller/recordfiltermodel.h"

class NbtDocumentController;

/// Filters the root records of an NBT document without rebuilding JavaScript
/// arrays in QML on every keystroke. Source presentation data is cached once per
/// document item change; the current record follows the document.
class NbtRecordFilterModel : public RecordFilterModel {
    Q_OBJECT
    Q_PROPERTY(NbtDocumentController* document READ document WRITE setDocument NOTIFY documentChanged)

   public:
    explicit NbtRecordFilterModel(QObject* parent = nullptr);

    [[nodiscard]] NbtDocumentController* document() const { return document_; }
    void setDocument(NbtDocumentController* document);

   signals:
    void documentChanged();

   private:
    void rebuildSourceEntries();

    QPointer<NbtDocumentController> document_;
};

#endif  // BEDROCKMAP_NBTRECORDFILTERMODEL_H

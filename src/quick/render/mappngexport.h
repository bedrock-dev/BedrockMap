#pragma once

#include <QtQml/qqmlregistration.h>

#include "controller/mapcontroller.h"

class MapPngExport : public QObject {
    Q_OBJECT
    QML_ELEMENT
   public:
    using QObject::QObject;
    Q_INVOKABLE bool start(MapController* controller, const QUrl& url, int area, int pixelsPerChunk, bool transparent, bool outline);
};

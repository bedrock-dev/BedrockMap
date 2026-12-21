#pragma once
#include <QUrl>
#include <memory>

#include "render/mapexportrequest.h"

class AsyncLevelLoader;
class QOffscreenSurface;

/// Construct on the QGuiApplication thread. Invoke the job on a worker
/// while keeping the loader open and the request immutable.
class MapExporter {
   public:
    MapExporter();
    [[nodiscard]] bool isValid() const;
    [[nodiscard]] QString operator()(AsyncLevelLoader& loader, const MapExportJob& job, MapExportProgress& progress) const;

   private:
    std::shared_ptr<QOffscreenSurface> surface_;
};

#pragma once
#include <QImage>
#include <functional>
#include <span>

#include "render/mapexportrequest.h"

class AsyncLevelLoader;
class QThreadPool;
class QUrl;

using RenderMapTile = std::function<QString(QPoint, QImage&)>;
QString writeMapTiles(const QUrl& folder, AsyncLevelLoader& loader, const MapExportRequest& request, MapExportProgress& progress,
                      QThreadPool& workers, std::span<const MapExportRequest> maps, const RenderMapTile& render);

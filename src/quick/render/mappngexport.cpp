#include "mappngexport.h"

#include "export/mapexporter.h"

bool MapPngExport::start(MapController* controller, const QUrl& url, int area, int pixelsPerChunk, bool transparent, bool outline) {
    if (!controller || url.isEmpty()) return false;
    MapExporter job;
    MapOutputConfig output;
    output.destination = url;
    output.pixelsPerChunk = pixelsPerChunk;
    output.transparent = transparent;
    return job.isValid() && controller->startPngExport(area, output, outline, std::move(job));
}

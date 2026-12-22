#include "loader/chunkoperator.h"

#include <qlogging.h>

#include <QUrl>
#include <functional>

#include "io/documentio.h"
#include "loader/asynclevelloader.h"
#include "loader/exportedregion.h"
#include "loguru/loguru.hpp"

namespace {

    std::vector<bl::chunk_pos> selectedChunks(const QRegion& region, int dim) {
        std::vector<bl::chunk_pos> chunks;
        ChunkOperator::forEachChunkInRegion(region, dim, [&](const auto& pos) { chunks.push_back(pos); });
        return chunks;
    }
}  // namespace

bool ChunkOperator::exportRegion(const QRegion& chunkRegion, const QUrl& url, AsyncLevelLoader& loader, int dim) {
    ExportedRegion region;
    ChunkOperator::forEachChunkInRegion(chunkRegion, dim, [&](const bl::chunk_pos& cp) {
        if (auto raw = loader.getRawChunk(cp)) region.addChunk(*raw);
    });

    auto data = region.serialize();
    if (region.isEmpty()) return false;
    const QByteArray bytes(data.data(), static_cast<qsizetype>(data.size()));
    const QString error = io::DocumentIo::writeBytes(url, bytes);
    if (!error.isEmpty()) {
        LOG_F(WARNING, "ChunkExporter: cannot write to %s", url.toString(QUrl::FullyEncoded).toStdString().c_str());
        return false;
    }
    LOG_F(INFO, "ChunkOperator: exported %d chunks to %s", static_cast<int>(region.chunkCount()),
          url.toString(QUrl::FullyEncoded).toStdString().c_str());
    return true;
}

ChunkEditResult ChunkOperator::importRegion(ExportedRegion region, AsyncLevelLoader& loader, QPoint offset, int dimension) {
    // Relocate a copy so retries preserve source coordinates, actor IDs and NBT.
    for (auto& chunk : region.chunks()) {
        const auto pos = chunk.pos();
        chunk.move_to(bl::chunk_pos(pos.x + offset.x(), pos.z + offset.y(), dimension), &loader.level());
    }
    return loader.putRawChunks(region.chunks());
}

ChunkEditResult ChunkOperator::deleteRegion(const QRegion& chunkRegion, AsyncLevelLoader& loader, int dim) {
    return loader.deleteChunks(selectedChunks(chunkRegion, dim));
}

ChunkEditResult ChunkOperator::deleteOutsideRegion(const QRegion& keepRegion, AsyncLevelLoader& loader, int dim,
                                                   std::vector<bl::chunk_pos>* affected_regions) {
    const auto chunks = loader.chunkCoords().chunksInDimension(dim);
    std::vector<bl::chunk_pos> deletions;
    deletions.reserve(chunks.size());
    for (const auto& cp : chunks) {
        if (keepRegion.contains(QPoint(cp.x, cp.z))) continue;
        deletions.push_back(cp);
    }
    auto result = loader.deleteChunks(deletions);
    if (affected_regions) *affected_regions = result.affectedRegions;
    return result;
}

ChunkEditResult ChunkOperator::createVoid(const QRegion& chunkRegion, AsyncLevelLoader& loader, int dim) {
    LOG_F(INFO, "Create void!");
    return loader.createVoidChunks(selectedChunks(chunkRegion, dim));
}

ChunkEditResult ChunkOperator::setRegionBiome(const QRegion& chunkRegion, AsyncLevelLoader& loader, bl::biome biome, int dim) {
    return loader.setChunkBiomes(selectedChunks(chunkRegion, dim), biome);
}

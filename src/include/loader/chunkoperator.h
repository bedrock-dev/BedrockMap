#ifndef BEDROCKMAP_CHUNKOPERATOR_H
#define BEDROCKMAP_CHUNKOPERATOR_H

#include <QRegion>
#include <QUrl>
#include <vector>

#include "bedrock_key.h"
#include "loader/chunkeditservice.h"
#include "loader/exportedregion.h"

class AsyncLevelLoader;

/// Helper that operates on selected chunk regions (export, import, delete, etc.).
class ChunkOperator {
   public:
    ChunkOperator() = delete;

    static void forEachChunkInRegion(const QRegion& region, int dim, const auto& visit) {
        for (const QRect& rect : region)
            for (int x = rect.left(); x <= rect.right(); ++x)
                for (int z = rect.top(); z <= rect.bottom(); ++z) visit(bl::chunk_pos{x, z, dim});
    }

    /// Export all chunks inside the given QRegion to a binary file.
    static bool exportRegion(const QRegion& chunkRegion, const QUrl& url, AsyncLevelLoader& loader, int dim);

    /// Import all chunks from an ExportedRegion into the level.
    static ChunkEditResult importRegion(ExportedRegion region, AsyncLevelLoader& loader, QPoint offset, int dimension);

    static ChunkEditResult deleteRegion(const QRegion& chunkRegion, AsyncLevelLoader& loader, int dim);

    /// Mark every indexed chunk in the dimension for deletion except those in
    /// `keepRegion`. `affected_regions` receives each 8x8 chunk region that
    /// contained at least one deleted chunk.
    static ChunkEditResult deleteOutsideRegion(const QRegion& keepRegion, AsyncLevelLoader& loader, int dim,
                                               std::vector<bl::chunk_pos>* affected_regions = nullptr);

    static ChunkEditResult createVoid(const QRegion& chunkRegion, AsyncLevelLoader& loader, int dim);

    static ChunkEditResult setRegionBiome(const QRegion& chunkRegion, AsyncLevelLoader& loader, bl::biome biome, int dim);
};

#endif  // BEDROCKMAP_CHUNKOPERATOR_H

#ifndef BEDROCKMAP_RAWCHUNKCACHE_H
#define BEDROCKMAP_RAWCHUNKCACHE_H

#include <memory>
#include <optional>
#include <unordered_map>

#include "bedrock_key.h"
#include "bedrock_level.h"
#include "chunk.h"
#include "leveldb/write_batch.h"

class RawChunkCache {
   public:
    struct CachedChunk {
        std::optional<bl::raw_chunk> chunk;
        bool shouldDelete = false;
    };

    bool empty() const { return cache_.empty(); }
    bool isDirty() const { return !cache_.empty(); }

    void putChunk(const bl::chunk_pos& pos, const bl::raw_chunk& chunk);

    [[nodiscard]] std::unique_ptr<bl::chunk> readChunk(const bl::chunk_pos& pos,
                                                       bl::chunk_load_policy policy = bl::chunk_load_policy::All) const;

    std::optional<bl::raw_chunk> getRawChunk(const bl::chunk_pos& pos) const;

    bool hasChunk(const bl::chunk_pos& pos) const;

    // A cache miss differs from an explicitly deleted chunk.
    std::optional<bool> cachedPresence(const bl::chunk_pos& pos) const {
        const auto it = cache_.find(pos);
        if (it == cache_.end()) return std::nullopt;
        return !it->second.shouldDelete && it->second.chunk.has_value();
    }

    // Put an explicit missing marker without retaining the chunk payload.
    void putMissing(const bl::chunk_pos& pos);

    // Write all cached raw_chunks into the batch. The cache is retained until
    // the database confirms the batch succeeded.
    void commit(bl::bedrock_level& level, leveldb::WriteBatch& batch);

    void clear();

    // Returns (empty_chunk_count, non_empty_chunk_count)
    std::pair<int, int> chunkCounts() const;

   private:
    static bool isNonEmpty(const CachedChunk& chunk);
    void decrementCount(const CachedChunk& chunk);
    void incrementCount(const CachedChunk& chunk);

   public:
    std::unordered_map<bl::chunk_pos, CachedChunk> cache_;

   private:
    int empty_count_{0};
    int non_empty_count_{0};
};

#endif  // BEDROCKMAP_RAWCHUNKCACHE_H

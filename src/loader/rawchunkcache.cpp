#include "loader/rawchunkcache.h"

#include "chunk.h"
#include "loguru/loguru.hpp"

std::pair<int, int> RawChunkCache::chunkCounts() const { return {empty_count_, non_empty_count_}; }

bool RawChunkCache::isNonEmpty(const CachedChunk& chunk) {
    return !chunk.shouldDelete && chunk.chunk && !chunk.chunk->get_sub_chunks().empty();
}

void RawChunkCache::decrementCount(const CachedChunk& chunk) {
    if (isNonEmpty(chunk)) {
        --non_empty_count_;
    } else {
        --empty_count_;
    }
}

void RawChunkCache::incrementCount(const CachedChunk& chunk) {
    if (isNonEmpty(chunk)) {
        ++non_empty_count_;
    } else {
        ++empty_count_;
    }
}

void RawChunkCache::putChunk(const bl::chunk_pos& pos, const bl::raw_chunk& chunk) {
    auto it = cache_.find(pos);
    if (it != cache_.end()) decrementCount(it->second);
    const CachedChunk entry{chunk};
    cache_.insert_or_assign(pos, entry);
    incrementCount(entry);
}

bl::chunk* RawChunkCache::getChunk(const bl::chunk_pos& pos, bl::chunk_load_policy policy) const {
    auto it = cache_.find(pos);
    // if a chunk are mark as deleted in cache, we think is does not exist
    if (it == cache_.end() || it->second.shouldDelete || !it->second.chunk) return nullptr;
    auto* c = new bl::chunk(pos);
    c->deserialize(*it->second.chunk, policy);
    return c;
}

std::optional<bl::raw_chunk> RawChunkCache::getRawChunk(const bl::chunk_pos& pos) const {
    auto it = cache_.find(pos);
    // if a chunk are mark as deleted in cache, we think is does not exist
    if (it == cache_.end() || it->second.shouldDelete || !it->second.chunk) return std::nullopt;
    return *it->second.chunk;
}

bool RawChunkCache::hasChunk(const bl::chunk_pos& pos) const { return cache_.find(pos) != cache_.end(); }

void RawChunkCache::putMissing(const bl::chunk_pos& pos) {
    auto it = cache_.find(pos);
    if (it != cache_.end()) {
        decrementCount(it->second);
        it->second.shouldDelete = true;
        it->second.chunk.reset();
        incrementCount(it->second);
    } else {
        const auto [inserted, _] = cache_.emplace(pos, CachedChunk{std::nullopt, true});
        incrementCount(inserted->second);
    }
}

void RawChunkCache::clear() {
    cache_.clear();
    empty_count_ = 0;
    non_empty_count_ = 0;
}

void RawChunkCache::commit(bl::bedrock_level& level, leveldb::WriteBatch& batch) {
    LOG_F(INFO, "Cache size is %llu", static_cast<unsigned long long>(cache_.size()));
    for (auto& [pos, entry] : cache_) {
        if (entry.shouldDelete) {
            bl::raw_chunk raw(pos);
            if (raw.read(level)) raw.write(batch, true);
        } else if (entry.chunk) {
            entry.chunk->write(batch, false);
        }
    }
}

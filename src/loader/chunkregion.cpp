#include "loader/chunkregion.h"

#include <QString>
#include <algorithm>
#include <bitset>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "base/config.h"
#include "bedrock_key.h"
#include "color.h"
#include "data_3d.h"
#include "loader/asynclevelloader.h"
#include "model/mapviewstate.h"
#include "palette.h"
#include "render/oblique.h"
#include "render/rendertimings.h"
#include "render/terraintiles.h"
#include "sub_chunk.h"

namespace {
    // Find only the first air run below the top. A missing sub-chunk inside
    // the stored Y range is empty space. Unknown blocks are not reliable gaps.
    uint16_t firstShadowGap(const bl::chunk& chunk, int x, int z, int top, int minY) {
        using namespace terrain_height_codec;
        int thickness = 1;
        int gap = 0;
        for (int y = top - 1; y >= minY; --y) {
            const auto* entry = chunk.get_block_entry(x, y, z);
            if (entry && entry->is_unknown) return 0;
            if (!entry || entry->is_air) {
                if (++gap > max_gap) return 0;
            } else if (gap) {
                return static_cast<uint16_t>((gap << thickness_bits) | thickness);
            } else if (++thickness > max_thickness) {
                return 0;
            }
        }
        return 0;
    }

    void readTerrainColumn(ChunkRegion& region, bl::chunk& chunk, const MapFilter& filter, int rw, int rh, int chx, int chz, int y,
                           int y_solid, bool transparentWater) {
        const int x = (rw << 4) + chx;
        const int z = (rh << 4) + chz;
        const auto* raw_info = chunk.get_block_entry(chx, y, chz);
        if (!raw_info) return;
        const auto biome = chunk.get_biome(chx, y, chz);

        const auto* solid_info = raw_info;
        int16_t solid_height = static_cast<int16_t>(y);
        if (y_solid >= chunk.get_y_range().first && y_solid < y) {
            const auto* solid_entry = chunk.get_block_entry(chx, y_solid, chz);
            if (solid_entry) {
                solid_info = solid_entry;
                solid_height = static_cast<int16_t>(y_solid);
            }
        }

        const bool transparent_water_overlay = transparentWater && raw_info->is_water && solid_height < y;
        const auto& render_info = transparent_water_overlay ? solid_info : raw_info;

        auto& tips = region.tips_info_[x][z];
        tips.block_id = render_info->runtime_id >= 0 ? render_info->runtime_id : region.internBlockName(render_info->name);
        tips.biome = chunk.get_top_biome(chx, chz);
        tips.height = static_cast<int16_t>(y);
        tips.solid_height = solid_height;
        if (region.shadow_gaps_ready && !raw_info->is_water)
            tips.shadow_gap = firstShadowGap(chunk, chx, chz, y, chunk.get_y_range().first);
        const auto& gpu_base = transparent_water_overlay ? solid_info : raw_info;
        tips.gpu_base_color = qRgba(gpu_base->base_color.r, gpu_base->base_color.g, gpu_base->base_color.b, gpu_base->base_color.a);
        tips.gpu_tint_kind = static_cast<uint8_t>(gpu_base->tint_kind);
        tips.gpu_water_overlay = transparent_water_overlay;
        tips.gpu_biome_visible = (filter.biomes_list_.count(biome) == 0) == filter.biome_black_mode_;
    }

    void readChunkCaves(bl::chunk& chunk, const MapFilter& filter, int rw, int rh, ChunkRegion& region, int min_y, int max_y,
                        bool transparentWater) {
        for (int x = 0; x < 16; ++x) {
            for (int z = 0; z < 16; ++z) {
                const auto [top_y, solid_y] = chunk.get_top_y(x, z, max_y);
                const int surface_y = std::max(top_y, solid_y);
                if (surface_y <= min_y) continue;

                int air_run = 0;
                int solid_run = 0;
                int solid_burden = 0;
                bool ceiling_has_leaves = false;

                // Select the highest two-block-high space below the surface with sufficient cover.
                for (int y = surface_y; y > min_y; --y) {
                    const auto* current = chunk.get_block_entry(x, y, z);
                    if (!current || current->is_air) {
                        ++air_run;
                        solid_run = 0;
                    } else if (!current->is_unknown) {
                        if (solid_run == 0) ceiling_has_leaves = bl::is_leaves_block(current->name);
                        ++solid_run;
                        if (!current->is_water) ++solid_burden;
                        air_run = 0;
                    }

                    if (air_run < 2) continue;

                    const auto* floor = chunk.get_block_entry(x, y - 1, z);
                    if (!floor || floor->is_air || floor->is_unknown) continue;
                    if (solid_burden < 3 || ceiling_has_leaves) continue;

                    if ((filter.blocks_list_.count(floor->name) == 0) == filter.block_black_mode_)
                        readTerrainColumn(region, chunk, filter, rw, rh, x, z, y - 1, y - 1, transparentWater);
                    break;
                }
            }
        }
    }

    void readChunkTerrain(bl::chunk& chunk, const MapFilter& filter, int rw, int rh, ChunkRegion& region, bool transparentWater) {
        auto [min_y, max_y] = chunk.get_y_range();

        if (filter.cave_mode_) {
            readChunkCaves(chunk, filter, rw, rh, region, min_y, max_y, transparentWater);
            return;
        }

        if (filter.enable_layer_) {
            if (filter.layer > max_y || filter.layer < min_y) return;
            for (int x = 0; x < 16; ++x) {
                for (int z = 0; z < 16; ++z) {
                    const auto& block = chunk.get_block_name(x, filter.layer, z);
                    if ((filter.blocks_list_.count(block) == 0) == filter.block_black_mode_)
                        readTerrainColumn(region, chunk, filter, rw, rh, x, z, filter.layer, filter.layer, transparentWater);
                }
            }
            return;
        }

        if (filter.isBlockFilterDefault()) {
            for (int x = 0; x < 16; ++x) {
                for (int z = 0; z < 16; ++z) {
                    auto [top_y, solid_y] = chunk.get_top_y(x, z, max_y);
                    if (top_y >= min_y) readTerrainColumn(region, chunk, filter, rw, rh, x, z, top_y, solid_y, transparentWater);
                }
            }
            return;
        }

        for (int x = 0; x < 16; ++x) {
            for (int z = 0; z < 16; ++z) {
                int y = chunk.get_height(x, z);
                if (y < min_y) continue;
                bool found = false;
                int found_y = min_y - 1;
                int solid_y = min_y - 1;
                while (y >= min_y) {
                    const auto& block = chunk.get_block_name(x, y, z);
                    if (!found && (filter.blocks_list_.count(block) == 0) == filter.block_black_mode_) {
                        found = true;
                        found_y = y;
                        if (!bl::is_water_block_name(block)) {
                            solid_y = y;
                            break;
                        }
                        --y;
                        continue;
                    }
                    if (found && !bl::is_air_block_name(block) && !bl::is_water_block_name(block)) {
                        solid_y = y;
                        break;
                    }
                    --y;
                }
                if (found) readTerrainColumn(region, chunk, filter, rw, rh, x, z, found_y, solid_y, transparentWater);
            }
        }
    }

    void readChunkActors(bl::chunk& chunk, const MapFilter& filter, ChunkRegion& region) {
        auto entities = chunk.entities();
        for (auto& entity : entities) {
            const auto identifier = entity->identifier();
            QString key = QString::fromUtf8(identifier.data(), static_cast<qsizetype>(identifier.size()));
            if (key.startsWith(QStringLiteral("minecraft:"))) key.remove(0, 10);
            if ((!filter.actors_list_.contains(key.toStdString())) == filter.actor_black_mode_)
                region.actors_[chunk.get_pos()][key].push_back(entity->pos());
        }
    }
}  // namespace

void RegionTimer::push(int64_t value) {
    this->values.push_back(value);
    if (this->values.size() > 20) {
        this->values.pop_front();
    }
}

ChunkRegion::~ChunkRegion() = default;

int ChunkRegion::internBlockName(const std::string& name) {
    const int gid = bl::block_name_to_runtime_id(name);
    if (gid >= 0) return gid;
    auto it = this->local_block_ids_.find(name);
    if (it != this->local_block_ids_.end()) return it->second;
    this->local_block_names_.push_back(name);
    const int lid = -static_cast<int>(this->local_block_names_.size());
    this->local_block_ids_.emplace(name, lid);
    return lid;
}

std::string ChunkRegion::blockName(int id) const {
    if (id >= 0) return bl::block_runtime_id_to_full_name(id);
    const int idx = -id - 1;
    if (idx >= 0 && idx < static_cast<int>(this->local_block_names_.size())) {
        return this->local_block_names_[idx];
    }
    return std::string();
}

qsizetype ChunkRegion::estimatedBytes() const {
    // Include dynamic payloads and approximate tree/hash node overhead.
    constexpr qsizetype node = 4 * sizeof(void*);
    qsizetype bytes = sizeof(*this) + HSAs_.capacity() * sizeof(bl::hardcoded_spawn_area);
    for (const auto& [pos, types] : actors_) {
        bytes += node + sizeof(pos) + sizeof(types);
        for (const auto& [name, positions] : types)
            bytes += node + sizeof(name) + name.capacity() * sizeof(QChar) + sizeof(positions) + positions.capacity() * sizeof(bl::vec3);
    }
    bytes += local_block_names_.capacity() * sizeof(std::string) + local_block_ids_.bucket_count() * sizeof(void*);
    for (const auto& name : local_block_names_) bytes += name.capacity() * 2 + sizeof(std::string) + node;
    return bytes + obliqueImage.sizeInBytes();
}

bool TerrainTileRequest::needsShadowGaps(const MapFilter& filter, const setting::Settings& settings) const {
    return enabled && projection == TerrainProjection::TopDown && layer == 0 && blocks_per_texel == 1 && settings.gpuShadowGaps &&
           settings.gpuShadowStrength > 0.f && settings.cpuShadowLevel > 0 && !filter.cave_mode_ && filter.isBlockFilterDefault();
}

void LoadRegionTask::run() {
    auto begin = std::chrono::steady_clock::now();
    const auto timings = loader_ ? loader_->timings() : std::shared_ptr<RenderTimings>{};
    const RenderTimingScope region_scope(timings.get(), QStringLiteral("Region bake"));
    auto region = std::make_shared<ChunkRegion>();
    const bool preview = tile_request_.enabled && tile_request_.projection == TerrainProjection::Oblique;
    if (preview) {
        region->obliqueLayer = tile_request_.layer;
        filter_.cave_mode_ = region->obliqueLayer == MapRenderOptions::Cave;
        if (filter_.cave_mode_) filter_.enable_layer_ = false;
    }
    const auto& settings = loader_->settings();
    const float shadowStrength = oblique::shadowStrength(settings);
    const bool shadows = preview && !filter_.cave_mode_ && shadowStrength > 0.f;
    oblique::SunStrip sun(shadowStrength);
    region->shadow_gaps_ready = tile_request_.needsShadowGaps(filter_, settings);
    const auto policy = bl::chunk_load_policy::Terrain | bl::chunk_load_policy::Actor | bl::chunk_load_policy::HSA;

    int64_t raw_read_ns = 0, subchunk_decode_ns = 0, biome_decode_ns = 0, actor_decode_ns = 0, other_decode_ns = 0;
    int chunk_count = 0;
    std::chrono::steady_clock::duration loading{};
    // Consume each decoded chunk immediately. Holding 64 decoded chunks per
    // worker multiplies the peak memory cost by the size of the thread pool.
    for (int ix = 0; ix < constant::RW; ++ix) {
        const int x = preview ? constant::RW - 1 - ix : ix;
        bool seedSun = shadows;
        for (int iz = 0; iz < constant::RW; ++iz) {
            const int z = preview ? constant::RW - 1 - iz : iz;
            const int index = x * constant::RW + z;
            const bl::chunk_pos p{pos_.x + x, pos_.z + z, pos_.dim};
            if (loader_->chunkPresence(p) == AsyncLevelLoader::ChunkPresence::Absent) continue;
            if (seedSun) {
                // Continue the sunlight sweep from the neighbouring region.
                // Read only terrain, and only as far as the first receiver needs.
                const RenderTimingScope sweep(timings.get(), QStringLiteral("Oblique shadow border"));
                sun.reset();
                for (int rz = z + oblique::shadowReach / 16; rz >= constant::RW; --rz) {
                    const bl::chunk_pos caster{p.x, pos_.z + rz, p.dim};
                    if (loader_->chunkPresence(caster) == AsyncLevelLoader::ChunkPresence::Absent) continue;
                    const auto border = loader_->readChunk(caster, bl::chunk_load_policy::Terrain);
                    if (border && border->loaded()) sun.seed(*border, rz, filter_);
                }
                seedSun = false;
            }
            const auto start = std::chrono::steady_clock::now();
            RenderTimingScope phase(timings.get(), QStringLiteral("Chunk load"));
            auto chunk = loader_->readChunk(p, policy);
            loading += std::chrono::steady_clock::now() - start;
            if (!chunk || !chunk->loaded()) continue;
            ++chunk_count;
            const auto& stats = chunk->load_timings();
            raw_read_ns += stats.raw_read_ns;
            subchunk_decode_ns += stats.subchunk_decode_ns;
            biome_decode_ns += stats.biome_decode_ns;
            actor_decode_ns += stats.actor_decode_ns;
            other_decode_ns += stats.other_decode_ns;

            phase.next(QStringLiteral("Read terrain data"));
            region->valid = true;
            region->chunk_bit_map_.set(index);
            readChunkTerrain(*chunk, filter_, x, z, *region, settings.transparentWater);
            if (preview)
                oblique::drawChunk(region->obliqueImage, *region, *chunk, x, z, shadows ? &sun : nullptr, filter_, settings.gpuAoStrength);
            phase.next(QStringLiteral("Read actor data"));
            readChunkActors(*chunk, filter_, *region);
            for (const auto& area : chunk->HSAs()) region->HSAs_.append(area);
        }
    }

    if (preview) {
        const int originY = filter_.enable_layer_ ? filter_.layer + 1 : oblique::referenceY;
        oblique::crop(region->obliqueImage, filter_.cave_mode_ ? 16 : originY);
    }
    TerrainTileSnapshot tile;
    if (tile_request_.enabled && region->valid) {
        const RenderTimingScope scope(timings.get(), QStringLiteral("Build first tile"));
        tile = TerrainTiles::buildSnapshot(*region, this->pos_, tile_request_.blocks_per_texel, tile_request_.layer, settings,
                                           tile_request_.projection);
    }

    auto total_end = std::chrono::steady_clock::now();
    auto load_time = std::chrono::duration_cast<std::chrono::microseconds>(loading).count();
    auto render_time = std::chrono::duration_cast<std::chrono::microseconds>(total_end - begin - loading).count();
    if (chunk_count > 0) {
        load_time /= chunk_count;
        render_time /= chunk_count;
    }
    RegionRenderResult result;
    result.pos = pos_;
    result.region = std::move(region);
    result.load_time = load_time;
    const auto mean_load_time = [chunk_count](int64_t total_ns) { return chunk_count > 0 ? total_ns / chunk_count / 1000 : 0; };
    result.raw_read_time = mean_load_time(raw_read_ns);
    result.subchunk_decode_time = mean_load_time(subchunk_decode_ns);
    result.biome_decode_time = mean_load_time(biome_decode_ns);
    result.actor_decode_time = mean_load_time(actor_decode_ns);
    result.other_decode_time = mean_load_time(other_decode_ns);
    result.render_time = render_time;
    result.tile = std::move(tile);
    emit finish(std::move(result));
}

int64_t RegionTimer::mean() const {
    return this->values.empty() ? 0 : std::accumulate(values.begin(), values.end(), 0ll) / static_cast<int64_t>(values.size());
}

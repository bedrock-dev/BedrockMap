#include <QCryptographicHash>
#include <QByteArray>
#include <QObject>
#include <QSize>
#include <QString>
#include <bit>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <windows.h>
#include <psapi.h>

#include "base/config.h"
#include "bedrock_key.h"
#include "benchmark_commands.h"
#include "benchmark_timer.h"
#include "color.h"
#include "loader/asynclevelloader.h"
#include "loader/chunkregion.h"
#include "loader/leveldbxor.h"
#include "leveldb/iterator.h"

namespace benchmark {
    namespace {

        struct Options {
            std::string world_path;
            BenchmarkTimerOptions timer;
            TerrainTileRequest tile{1, 0, true};
        };

        struct RunStats {
            bool valid{false};
            int chunks{0};
            bool has_chunks{false};
            qint64 load_us{0};
            qint64 raw_read_us{0};
            qint64 subchunk_decode_us{0};
            qint64 biome_decode_us{0};
            qint64 actor_decode_us{0};
            qint64 other_decode_us{0};
            qint64 render_us{0};
            QSize color_size;
            QSize surface_size;
            QByteArray tile_hash;
        };

        bool parseOptions(const std::vector<std::string_view>& arguments, Options& options) {
            if (arguments.empty() || arguments.size() > 3 || arguments.front() == "--help" || arguments.front() == "-h") return false;
            options.world_path = std::string(arguments.front());
            const auto parse = [](std::string_view arg, int& value) {
                const auto end = arg.data() + arg.size();
                const auto result = std::from_chars(arg.data(), end, value);
                return result.ec == std::errc{} && result.ptr == end;
            };
            auto& tile = options.tile;
            if (arguments.size() >= 2 && !parse(arguments[1], tile.blocks_per_texel)) return false;
            if (arguments.size() == 3 && !parse(arguments[2], tile.layer)) return false;
            return tile.blocks_per_texel > 0 && tile.blocks_per_texel <= constant::MAX_TERRAIN_BLOCKS_PER_TEXEL &&
                   std::has_single_bit(static_cast<unsigned>(tile.blocks_per_texel)) && tile.layer >= 0 && tile.layer <= 2;
        }

        std::optional<region_pos> findFirstRegion(bl::bedrock_level& level) {
            auto* database = level.db();
            if (!database) return std::nullopt;
            std::unique_ptr<leveldb::Iterator> iterator(database->NewIterator(level.bulk_read_options()));
            std::optional<region_pos> fallback;
            for (iterator->SeekToFirst(); iterator->Valid(); iterator->Next()) {
                const auto raw = iterator->key();
                const auto key = bl::chunk_key::parse(std::string_view(raw.data(), raw.size()));
                if (!key.valid()) continue;
                const region_pos region = constant::c2r(key.cp);
                if (key.cp.dim == 0) return region;
                if (!fallback) fallback = region;
            }
            if (!iterator->status().ok()) return std::nullopt;
            return fallback;
        }

        QByteArray imageBytes(const QImage& image) {
            if (image.isNull()) return {};
            return QByteArray(reinterpret_cast<const char*>(image.constBits()), static_cast<qsizetype>(image.sizeInBytes()));
        }

        QByteArray tileHash(const TerrainTileSnapshot& tile) {
            QCryptographicHash hash(QCryptographicHash::Sha256);
            hash.addData(imageBytes(tile.color));
            hash.addData(imageBytes(tile.surface));
            return hash.result().toHex().left(16);
        }

        std::uint64_t peakResidentBytes() {
            PROCESS_MEMORY_COUNTERS counters{};
            if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) return counters.PeakWorkingSetSize;
            return 0;
        }

        std::optional<RunStats> runOnce(AsyncLevelLoader& loader, const region_pos& region, const MapFilter& filter,
                                        const TerrainTileRequest& tile_request) {
            LoadRegionTask task(&loader, region, filter, tile_request);
            std::optional<RegionRenderResult> completed;
            QObject::connect(&task, &LoadRegionTask::finish, [&completed](RegionRenderResult result) {
                completed = std::move(result);
            });
            task.run();
            if (!completed || !completed->region) return std::nullopt;

            const int chunks = static_cast<int>(completed->region->chunk_bit_map_.count());
            RunStats stats;
            stats.valid = completed->region->valid;
            stats.chunks = chunks;
            stats.has_chunks = completed->region->chunk_bit_map_.any();
            stats.load_us = completed->load_time * chunks;
            stats.raw_read_us = completed->raw_read_time * chunks;
            stats.subchunk_decode_us = completed->subchunk_decode_time * chunks;
            stats.biome_decode_us = completed->biome_decode_time * chunks;
            stats.actor_decode_us = completed->actor_decode_time * chunks;
            stats.other_decode_us = completed->other_decode_time * chunks;
            stats.render_us = completed->render_time * chunks;
            stats.color_size = completed->tile.color.size();
            stats.surface_size = completed->tile.surface.size();
            stats.tile_hash = tileHash(completed->tile);
            return stats;
        }

    }  // namespace

    int runRegionBake(const std::vector<std::string_view>& arguments) {
        Options options;
        if (!parseOptions(arguments, options)) {
            std::printf("Usage: BedrockMapBenchmark region-bake <world-path> [blocks-per-texel] [layer]\n");
            return 1;
        }

        const QString world_path = QString::fromStdString(options.world_path);
        constant::initColorTable();

        AsyncLevelLoader loader(setting::current());
        loader.setPreloadAllChunkCoords(false);
        loader.setChunkOverviewEnabled(false);
        const std::string xor_key =
            leveldb_xor::isEncrypted(world_path) ? setting::current().leveldbXorKey.toStdString() : std::string{};
        if (!loader.open(options.world_path, xor_key)) {
            std::printf("region-bake: cannot open '%s'.\n", options.world_path.c_str());
            return 1;
        }

        const auto region = findFirstRegion(loader.level());
        if (!region) {
            std::printf("region-bake: no chunk region was found in '%s'.\n", options.world_path.c_str());
            return 1;
        }
        MapFilter filter;
        filter.cave_mode_ = options.tile.layer == 2;
        const BenchmarkTimer timer(options.timer);
        int invocation = 0;
        bool valid = true;
        std::vector<RunStats> measured;

        std::printf("\n== region bake ==\n");
        std::printf("world: %s\n", options.world_path.c_str());
        std::printf("region: (%d, %d), dimension %d, tile bpt %d layer %d\n", region->x, region->z, region->dim,
                    options.tile.blocks_per_texel, options.tile.layer);
        std::printf("runs: 1 warmup, 3 measured\n");
        std::printf("Uses the production LoadRegionTask, filter, chunk storage and tile builder.\n");
        std::fflush(stdout);

        const auto timing = timer.measure("region-bake", [&] {
            auto stats = runOnce(loader, *region, filter, options.tile);
            if (!stats || !stats->valid) {
                valid = false;
                return;
            }
            if (invocation++ >= 1) measured.push_back(std::move(*stats));
        });

        if (!valid || measured.empty()) {
            std::printf("region-bake: region is missing, invalid, or failed to bake.\n");
            return 1;
        }

        const RunStats& reference = measured.front();
        double load_ms = 0.0;
        double raw_read_ms = 0.0;
        double subchunk_decode_ms = 0.0;
        double biome_decode_ms = 0.0;
        double actor_decode_ms = 0.0;
        double other_decode_ms = 0.0;
        double render_ms = 0.0;
        for (const auto& stats : measured) {
            load_ms += stats.load_us / 1000.0;
            raw_read_ms += stats.raw_read_us / 1000.0;
            subchunk_decode_ms += stats.subchunk_decode_us / 1000.0;
            biome_decode_ms += stats.biome_decode_us / 1000.0;
            actor_decode_ms += stats.actor_decode_us / 1000.0;
            other_decode_ms += stats.other_decode_us / 1000.0;
            render_ms += stats.render_us / 1000.0;
            if (stats.chunks != reference.chunks || stats.has_chunks != reference.has_chunks ||
                stats.tile_hash != reference.tile_hash || stats.color_size != reference.color_size ||
                stats.surface_size != reference.surface_size)
                valid = false;
        }
        const double count = static_cast<double>(measured.size());
        load_ms /= count;
        raw_read_ms /= count;
        subchunk_decode_ms /= count;
        biome_decode_ms /= count;
        actor_decode_ms /= count;
        other_decode_ms /= count;
        render_ms /= count;

        std::printf("chunks: %d, populated: %s\n", reference.chunks, reference.has_chunks ? "yes" : "no");
        std::printf("wall: min %.2f, median %.2f, mean %.2f, max %.2f ms\n", timing.minimum_ms, timing.median_ms, timing.mean_ms,
                    timing.maximum_ms);
        std::printf("mean phases: load %.2f ms, terrain+tile %.2f ms\n", load_ms, render_ms);
        std::printf("mean load breakdown: raw read %.2f ms, subchunk decode %.2f ms, biome decode %.2f ms, actor decode %.2f ms, "
                    "other %.2f ms\n",
                    raw_read_ms, subchunk_decode_ms, biome_decode_ms, actor_decode_ms, other_decode_ms);
        std::printf("tile: %dx%d color, %dx%d surface, hash %s\n", reference.color_size.width(), reference.color_size.height(),
                    reference.surface_size.width(), reference.surface_size.height(), reference.tile_hash.constData());
        if (const auto peak = peakResidentBytes(); peak > 0)
            std::printf("process peak RSS: %.1f MiB\n", static_cast<double>(peak) / (1024.0 * 1024.0));
        std::printf("determinism: %s\n", valid ? "PASS" : "FAIL");
        return valid ? 0 : 1;
    }

}  // namespace benchmark

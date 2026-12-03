#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "bedrock_level.h"
#include "benchmark_commands.h"
#include "benchmark_timer.h"
#include "leveldb/iterator.h"
#include "loader/chunkcoords.h"
#include "loader/leveldbxor.h"

namespace benchmark {
    namespace {

        struct Options {
            std::string world_path;
            BenchmarkTimerOptions timer;
        };

        bool parseOptions(const std::vector<std::string_view>& arguments, Options& options) {
            if (arguments.size() != 1 || arguments.front() == "--help" || arguments.front() == "-h") return false;
            options.world_path = std::string(arguments.front());
            return true;
        }

    }  // namespace

    int runChunkCoordsRead(const std::vector<std::string_view>& arguments) {
        Options options;
        if (!parseOptions(arguments, options)) {
            std::printf("Usage: BedrockMapBenchmark chunkcoords-read <world-path>\n");
            return 1;
        }

        const QString world_path = QString::fromStdString(options.world_path);
        // Match ChunkStorage's production configuration: bulk scans use the
        // libdeflate-backed decompression allocator rather than the legacy path.
        bl::bedrock_level level{true};
        if (!leveldb_xor::isEncrypted(world_path)) level.set_xor_key({});
        if (!level.open(options.world_path)) {
            std::printf("chunkcoords-read: cannot open '%s'.\n", options.world_path.c_str());
            return 1;
        }
        if (!level.db()) {
            std::printf("chunkcoords-read: the opened level has no database.\n");
            return 1;
        }

        const BenchmarkTimer timer(options.timer);
        const std::atomic_bool never_stop{false};
        std::printf("\n== chunkcoords read ==\n");
        std::printf("world: %s\n", options.world_path.c_str());
        std::printf("runs: 1 warmup, 3 measured\n");
        std::printf("Production coordinate scan only: no chunk objects or rendering.\n");
        std::printf("These are warm-cache timings, not a cold-disk comparison.\n");
        std::fflush(stdout);

        bool valid = true;
        int iteration = 0;
        std::vector<ChunkCoordsLoadStats> measured;
        const auto timing = timer.measure("chunkcoords-read", [&] {
            ChunkCoordsIndex index;
            ChunkCoordsLoadStats stats;
            valid = index.load(level, never_stop, {}, &stats) && valid;
            if (iteration++ >= 1) measured.push_back(stats);
        });
        if (!valid || measured.empty()) {
            std::printf("chunkcoords-read: ChunkCoordsIndex::load failed.\n");
            return 1;
        }
        const auto& stats = measured.back();
        double scan = 0.0, ready = 0.0;
        for (const auto& run : measured) {
            scan += run.scan_ms;
            ready += run.index_ready_ms;
            if (run.scanned_keys != stats.scanned_keys || run.unique_chunks != stats.unique_chunks) valid = false;
        }
        const double count = static_cast<double>(measured.size());
        std::printf("keys: %llu visited, %llu chunks\n", static_cast<unsigned long long>(stats.scanned_keys),
                    static_cast<unsigned long long>(stats.unique_chunks));
        std::printf("wall: min %.2f, median %.2f, mean %.2f, max %.2f ms (includes index destruction)\n", timing.minimum_ms,
                    timing.median_ms, timing.mean_ms, timing.maximum_ms);
        std::printf("mean phases: scan %.2f, index-ready %.2f ms\n", scan / count, ready / count);
        std::printf("determinism: %s\n", valid ? "PASS" : "FAIL");
        return valid ? 0 : 1;
    }

}  // namespace benchmark

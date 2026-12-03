#ifndef BEDROCKMAP_BENCHMARK_COMMANDS_H
#define BEDROCKMAP_BENCHMARK_COMMANDS_H

#include <string_view>
#include <vector>

namespace benchmark {

    /// Runs the chunk-coordinate read benchmark. Arguments exclude the command
    /// name itself and start with the path to a Bedrock world.
    int runChunkCoordsRead(const std::vector<std::string_view>& arguments);

    /// Measures production ZIP packing for a world folder.
    int runMcworldExport(const std::vector<std::string_view>& arguments);

    /// Measures the production region bake task for one 8x8 chunk region.
    int runRegionBake(const std::vector<std::string_view>& arguments);

    void printUsage(const char* executable);

}  // namespace benchmark

#endif  // BEDROCKMAP_BENCHMARK_COMMANDS_H

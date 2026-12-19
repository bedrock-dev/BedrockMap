#include "benchmark_commands.h"

#include <cstdio>
#include <string_view>
#include <vector>

namespace benchmark {

void printUsage(const char* executable) {
    std::printf("Usage:\n");
    std::printf("  %s chunkcoords-read <world-path>\n", executable);
    std::printf("  %s mcworld-export <world-path>\n", executable);
    std::printf("  %s region-bake <world-path> [blocks-per-texel] [layer]\n", executable);
    std::printf("\n");
    std::printf("Tests:\n");
    std::printf("  chunkcoords-read  Measure the production chunk-coordinate scan.\n");
    std::printf("  mcworld-export    Measure production .mcworld ZIP packing.\n");
    std::printf("  region-bake       Measure the production region bake and tile build.\n");
    std::printf("\n");
    std::printf("Benchmarks call their production loader paths and run 1 warmup plus 3 measured passes.\n");
}

}  // namespace benchmark

int main(int argc, char* argv[]) {
    if (argc < 2) {
        benchmark::printUsage(argv[0]);
        return 1;
    }

    const std::string_view command = argv[1];
    if (command == "--help" || command == "-h" || command == "help") {
        benchmark::printUsage(argv[0]);
        return 0;
    }

    std::vector<std::string_view> arguments;
    arguments.reserve(static_cast<std::size_t>(argc - 2));
    for (int index = 2; index < argc; ++index) arguments.emplace_back(argv[index]);

    if (command == "chunkcoords-read") return benchmark::runChunkCoordsRead(arguments);
    if (command == "mcworld-export") return benchmark::runMcworldExport(arguments);
    if (command == "region-bake") return benchmark::runRegionBake(arguments);

    std::printf("Unknown benchmark '%.*s'.\n\n", static_cast<int>(command.size()), command.data());
    benchmark::printUsage(argv[0]);
    return 1;
}

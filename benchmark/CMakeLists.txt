# Console benchmark; reuse the shared core instead of recompiling loader code.
add_executable(BedrockMapBenchmark EXCLUDE_FROM_ALL
    main.cpp
    chunkcoords_read_benchmark.cpp
    mcworld_export_benchmark.cpp
    region_bake_benchmark.cpp
)

target_link_libraries(BedrockMapBenchmark PRIVATE
    BedrockMapCore
    Qt6::CorePrivate
    Psapi
)

qt_add_resources(BedrockMapBenchmark benchmark_colors
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/data/colors"
    BASE "${BEDROCK_LEVEL_ROOT}/data"
    FILES ${COLOR_FILES}
)


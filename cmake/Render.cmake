set(COLOR_FILES
    "${BEDROCK_LEVEL_ROOT}/data/block_color.json"
    "${BEDROCK_LEVEL_ROOT}/data/biome_color.json"
)

# Shared terrain GPU code and export jobs. No Qt Quick or QML dependency.
add_library(BedrockMapRender STATIC
    src/include/gpu/terrainshader.h
    src/include/export/mapexporter.h
    src/gpu/terrainshader.cpp
    src/gpu/offscreenrenderer.cpp
    src/gpu/offscreenrenderer.h
    src/export/mapexporter.cpp
    src/export/maptilewriter.cpp
    src/export/maptilewriter.h
)
target_link_libraries(BedrockMapRender PUBLIC BedrockMapCore PRIVATE Qt6::GuiPrivate)
target_include_directories(BedrockMapRender PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${Qt6Gui_DIR}/../../../include/QtGui/${Qt6Gui_VERSION}/QtGui"
)

qt_add_resources(BedrockMapRender color_tables
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/data/colors"
    BASE "${BEDROCK_LEVEL_ROOT}/data"
    FILES ${COLOR_FILES}
)

file(GLOB_RECURSE MAP_VIEWER_FILES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/res/mapviewer/*")
file(GLOB_RECURSE LEAFLET_FILES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/third/leaflet/*")
qt_add_resources(BedrockMapRender map_viewer
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/mapviewer"
    BASE "${PROJECT_SOURCE_DIR}/res/mapviewer"
    FILES ${MAP_VIEWER_FILES})
qt_add_resources(BedrockMapRender leaflet
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/mapviewer/leaflet"
    BASE "${PROJECT_SOURCE_DIR}/third/leaflet"
    FILES ${LEAFLET_FILES})

set(_terrain_lighting_defines)
if(ANDROID)
    set(_terrain_lighting_defines TERRAIN_MOBILE_LIGHTING)
endif()

qt_add_shaders(BedrockMapRender terrain_shaders
    DEFINES ${_terrain_lighting_defines}
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/shaders"
    BASE "${PROJECT_SOURCE_DIR}/src/gpu/shaders"
    # BATCHABLE lets Qt Quick's scene graph accept the vertex stage as a
    # batchable material; the keyword form is required here, not -b.
    BATCHABLE
    # Ship DXBC in the QSB on Windows. The terrain fragment shader has AO and
    # shadow marches; compiling it through D3DCompiler at first paint blocked
    # the render thread for several seconds.
    PRECOMPILE
    # GLES 3 provides explicit texture LOD and integer operations natively.
    GLSL "300 es,120,150"
    OPTIONS --qt6
    FILES
        src/gpu/shaders/terrainarray.vert
        src/gpu/shaders/terrainarray.frag
        src/gpu/shaders/oblique.frag
)

# Only the interactive view binds surface data for picking and grid lines.
qt_add_shaders(BedrockMapRender oblique_grid
    BATCHABLE
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/shaders"
    PRECOMPILE
    GLSL "300 es,120,150"
    OPTIONS --qt6
    DEFINES OBLIQUE_GRID
    FILES src/gpu/shaders/oblique.frag src/gpu/shaders/terrainarray.vert
    OUTPUTS oblique_grid.frag.qsb oblique_grid.vert.qsb
)

# Specialize the expensive loops at build time. Keep one source and the same
# resource bindings for every combination of the two independent settings.
set(_terrain_lite TERRAIN_NO_AO TERRAIN_NO_SHADOW)
set(_terrain_shadow TERRAIN_NO_AO ${_terrain_lighting_defines})
set(_terrain_ao TERRAIN_NO_SHADOW ${_terrain_lighting_defines})
set(_terrain_fragments "${CMAKE_CURRENT_BINARY_DIR}/.qsb/terrainarray.frag.qsb")
foreach(variant IN ITEMS lite shadow ao)
    set(fragment "terrainarray_${variant}.frag.qsb")
    qt_add_shaders(BedrockMapRender terrain_${variant}
        PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/shaders"
        PRECOMPILE
        GLSL "300 es,120,150"
        OPTIONS --qt6
        DEFINES ${_terrain_${variant}}
        FILES src/gpu/shaders/terrainarray.frag
        OUTPUTS ${fragment}
    )
    list(APPEND _terrain_fragments "${CMAKE_CURRENT_BINARY_DIR}/.qsb/${fragment}")
endforeach()

bedrockmap_configure_target(BedrockMapRender)

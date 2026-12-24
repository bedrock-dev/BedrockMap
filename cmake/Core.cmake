# Core library
# World data and CPU rendering. Keep controller metaobjects out of headless executables.
file(GLOB_RECURSE BEDROCKMAP_CORE_SOURCES CONFIGURE_DEPENDS
    src/base/*.cpp
    src/io/*.cpp
    src/loader/*.cpp
    src/render/*.cpp
    src/include/base/*.h
    src/include/io/*.h
    src/include/loader/*.h
    src/include/render/*.h
    # Plain geometry shared by terrain and voxel mesh preparation.
    src/include/model/chunkarea.h
    src/include/model/voxelselection.h
    src/model/voxelselection.cpp
)
if(EMSCRIPTEN)
    list(FILTER BEDROCKMAP_CORE_SOURCES EXCLUDE REGEX "/updatechecker\\.(cpp|h)$")
endif()

add_library(BedrockMapCore STATIC
    ${BEDROCKMAP_CORE_SOURCES}
)
qt_extract_metatypes(BedrockMapCore)

target_include_directories(BedrockMapCore PUBLIC
    ${PROJECT_SOURCE_DIR}/src/include
    ${PROJECT_SOURCE_DIR}/third
)

target_link_libraries(BedrockMapCore PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Concurrent
    bedrock-level
)
if(NOT EMSCRIPTEN)
    target_link_libraries(BedrockMapCore PUBLIC Qt6::Network)
endif()

# QZipReader and QZipWriter are Qt Core private APIs in this Qt version.
target_link_libraries(BedrockMapCore PRIVATE Qt6::CorePrivate)
# Use Qt's bundled PNG on SDKs that ship it, otherwise the platform libpng.
find_package(Qt6BundledLibpng QUIET)
if(TARGET Qt6::BundledLibpng)
    target_link_libraries(BedrockMapCore PRIVATE Qt6::BundledLibpng)
    target_compile_definitions(BedrockMapCore PRIVATE BEDROCKMAP_QT_PNG)
else()
    find_package(PNG REQUIRED)
    target_link_libraries(BedrockMapCore PRIVATE PNG::PNG)
endif()

target_compile_definitions(BedrockMapCore PUBLIC NOMINMAX)

# Session and presentation bindings used by the application and workspace consumers.
file(GLOB_RECURSE BEDROCKMAP_WORKSPACE_SOURCES CONFIGURE_DEPENDS
    src/controller/*.cpp
    src/model/*.cpp
    src/include/controller/*.h
    src/include/model/*.h
)
list(REMOVE_ITEM BEDROCKMAP_WORKSPACE_SOURCES ${BEDROCKMAP_CORE_SOURCES})
add_library(BedrockMapWorkspace STATIC EXCLUDE_FROM_ALL ${BEDROCKMAP_WORKSPACE_SOURCES})
target_link_libraries(BedrockMapWorkspace PUBLIC BedrockMapCore)
qt_extract_metatypes(BedrockMapWorkspace)

bedrockmap_configure_target(BedrockMapCore)
bedrockmap_configure_target(BedrockMapWorkspace)

if(WIN32 AND MINGW)
    # The crash handler lives in the core. ntdll provides
    # RtlLookupFunctionEntry/RtlVirtualUnwind; the vendored libbacktrace
    # reads the executable's DWARF so the toolchain needs no extra package.
    enable_language(C)
    add_subdirectory(${PROJECT_SOURCE_DIR}/third/libbacktrace libbacktrace)
    target_compile_definitions(BedrockMapCore PUBLIC BEDROCKMAP_ENABLE_CRASH_HANDLER=1)
    target_link_libraries(BedrockMapCore PUBLIC backtrace ntdll)
elseif(ANDROID)
    target_link_libraries(BedrockMapCore PUBLIC log)
endif()

# Assets keep their paths relative to res/ under one application prefix.
file(GLOB_RECURSE BEDROCKMAP_RESOURCE_FILES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/res/*.png"
    "${PROJECT_SOURCE_DIR}/res/*.jpg"
    "${PROJECT_SOURCE_DIR}/res/*.svg"
)
list(APPEND BEDROCKMAP_RESOURCE_FILES
    "${PROJECT_SOURCE_DIR}/res/fonts/JetBrainsMono-Regular.ttf"
)
if(ANDROID)
    list(APPEND BEDROCKMAP_RESOURCE_FILES
        "${PROJECT_SOURCE_DIR}/res/fonts/MiSans-Regular.ttf"
    )
endif()

# Target: BedrockMap (Qt Quick GUI)
file(GLOB_RECURSE QML_SOURCE_FILES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/qml/*.qml"
)
file(GLOB_RECURSE BEDROCKMAP_QUICK_SOURCES CONFIGURE_DEPENDS
    src/quick/*.cpp
    src/quick/*.h
)

qt_add_executable(BedrockMap)
bedrockmap_configure_target(BedrockMap PCH <QQmlEngine> <QQuickItem>)

set(BEDROCKMAP_ASSET_COMPRESSION_OPTIONS)
if(ANDROID OR EMSCRIPTEN)
    # Preserve the complete font and compress resource data even when the
    # default rcc savings threshold would leave a large font uncompressed.
    set(BEDROCKMAP_ASSET_COMPRESSION_OPTIONS --compress-algo zlib --compress 9 --threshold 0)
endif()
qt_add_resources(BedrockMap app_assets
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}"
    BASE "${PROJECT_SOURCE_DIR}/res"
    FILES ${BEDROCKMAP_RESOURCE_FILES}
    OPTIONS ${BEDROCKMAP_ASSET_COMPRESSION_OPTIONS}
)

# Keep the repository logo in place for packaging and icon generation.
set_source_files_properties("${PROJECT_SOURCE_DIR}/BedrockMap.svg"
    PROPERTIES QT_RESOURCE_ALIAS "icons/app.svg"
)
qt_add_resources(BedrockMap app_icon
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}"
    FILES "${PROJECT_SOURCE_DIR}/BedrockMap.svg"
)

foreach(qml_file IN LISTS QML_SOURCE_FILES)
    file(RELATIVE_PATH qml_alias "${PROJECT_SOURCE_DIR}/src/qml" "${qml_file}")
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_alias}")
endforeach()
set_source_files_properties(
    src/qml/AppErrorReporter.qml
    src/qml/FileDialogSupport.qml
    src/qml/SessionKindRegistry.qml
    src/qml/ShortcutRegistry.qml
    src/qml/Theme.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(BedrockMap
    URI BedrockMap
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/BedrockMap"
    QML_FILES ${QML_SOURCE_FILES}
    SOURCES ${BEDROCKMAP_QUICK_SOURCES}
)

target_include_directories(BedrockMap PRIVATE
    "${PROJECT_SOURCE_DIR}/src/quick"
    "${PROJECT_SOURCE_DIR}/src/quick/dialogs"
    "${PROJECT_SOURCE_DIR}/src/quick/render"
)

target_link_libraries(BedrockMap PRIVATE
    BedrockMapWorkspace
    BedrockMapRender
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickPrivate
    Qt6::GuiPrivate
    Qt6::QuickDialogs2Private
    Qt6::QuickDialogs2UtilsPrivate
    Qt6::QuickTemplates2Private
    Qt6::Svg
)

set(TS_FILES
    translations/zh_CN.ts
    translations/en.ts
)

# Shared translations
# The application embeds the catalogs; the core is scanned for its tr() strings.
qt6_add_translations(TARGETS BedrockMap
    SOURCE_TARGETS BedrockMap BedrockMapCore BedrockMapWorkspace BedrockMapRender
    TS_FILES ${TS_FILES}
    LUPDATE_OPTIONS -locations none
    RESOURCE_PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/i18n"
)

# QML runtime setup
# QRhi's public headers are versioned below the QtGui include directory.
target_include_directories(BedrockMap PRIVATE
    "${Qt6Gui_DIR}/../../../include/QtGui/${Qt6Gui_VERSION}/QtGui"
)

qt_add_shaders(BedrockMap voxel_rhi_shaders
    PREFIX "${BEDROCKMAP_RESOURCE_PREFIX}/shaders"
    BASE "${PROJECT_SOURCE_DIR}/src/quick/shaders"
    PRECOMPILE
    GLSL "300 es,120,150"
    OPTIONS --qt6
    FILES
        src/quick/shaders/voxelrhi.vert
        src/quick/shaders/voxeloverlay.vert
        src/quick/shaders/voxelrhi.frag
)

if(WIN32)
    include(cmake/Windows.cmake)
elseif(ANDROID)
    include(cmake/Android.cmake)
elseif(EMSCRIPTEN)
    include(cmake/Wasm.cmake)
endif()

# Keep the standalone QML executable runnable directly from the build tree.
# Some Qt installations do not expose their QML import path to applications
# launched outside Qt Creator.
get_filename_component(QT_BUILD_ROOT "${Qt6_DIR}/../../.." ABSOLUTE)
set(QT_QML_IMPORT_ROOT "${QT_BUILD_ROOT}/qml")
if(NOT ANDROID AND NOT EMSCRIPTEN)
    add_custom_command(TARGET BedrockMap POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${QT_QML_IMPORT_ROOT}/QtQml"
                "$<TARGET_FILE_DIR:BedrockMap>/qml/QtQml"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${QT_QML_IMPORT_ROOT}/QtQuick"
                "$<TARGET_FILE_DIR:BedrockMap>/qml/QtQuick"
        VERBATIM
    )
endif()

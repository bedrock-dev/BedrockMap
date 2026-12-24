cmake_minimum_required(VERSION 3.16)

# Toolchain
# Resolve Qt from QT_ROOT so local builds do not depend on a system install.
set(CMAKE_PREFIX_PATH $ENV{QT_ROOT})
message(STATUS "QT_ROOT environment variable: $ENV{QT_ROOT}")
message(STATUS "CMAKE_PREFIX_PATH: ${CMAKE_PREFIX_PATH}")
if(POLICY CMP0074)
    cmake_policy(SET CMP0074 NEW)
endif()

# Project
# Qt Quick application and its data layer.
project(BedrockMap VERSION 1.8.0 LANGUAGES CXX)
include(cmake/Version.cmake)

# Qt AUTOGEN handles resources and moc for the data layer and Qt Quick application.
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -finput-charset=utf-8 -fexec-charset=utf-8")

# Private Qt modules are an intentional part of the scene-graph backend.
set(QT_NO_PRIVATE_MODULE_WARNING ON)

option(BEDROCKMAP_BUILD_GUI "Build the Qt Quick application" ON)
find_package(Qt6 REQUIRED COMPONENTS Core CorePrivate Concurrent Gui GuiPrivate ShaderTools Network)
if(BEDROCKMAP_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS
        Qml Quick QuickPrivate QuickDialogs2Private QuickDialogs2UtilsPrivate
        QuickTemplates2Private Svg LinguistTools)
    qt_policy(SET QTP0001 NEW)
    qt_policy(SET QTP0004 NEW)
endif()

if(EMSCRIPTEN)
    # Optimize the project and its data library for download size in web releases.
    add_compile_options("$<$<CONFIG:Release>:-Os>")
endif()

# Pure C++ data layer. Its standalone scripts own the unit-test builds, so keep
# GoogleTest out of this tree while leaving its nbt benchmark available.
set(BEDROCK_LEVEL_ROOT "${PROJECT_SOURCE_DIR}/bedrock-level")
set(BEDROCK_LEVEL_BUILD_TESTS OFF CACHE BOOL "Disable bedrock-level tests in the GUI build" FORCE)
set(BEDROCK_LEVEL_BUILD_BENCHMARKS ON CACHE BOOL "Build bedrock-level benchmarks" FORCE)
add_subdirectory(${BEDROCK_LEVEL_ROOT} bedrock-level)

set(BEDROCKMAP_RESOURCE_PREFIX "/bedrockmap")
# Keep Qt resource aliases and generated files relative to the root build directory.
include(cmake/BuildOptions.cmake)
include(cmake/Core.cmake)
include(cmake/Render.cmake)

# Desktop CLI is also available when the Qt Quick application is disabled.
if(NOT ANDROID AND NOT EMSCRIPTEN)
    add_executable(BedrockMapCLI src/cli/main.cpp)
    bedrockmap_configure_target(BedrockMapCLI CLI)
    target_link_libraries(BedrockMapCLI PRIVATE BedrockMapRender)
    set_target_properties(BedrockMapCLI PROPERTIES AUTOMOC OFF AUTORCC OFF)
    target_include_directories(BedrockMapCLI SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third/CLI11")
endif()

# Target: BedrockMapBenchmark (console, excluded from normal builds)
add_subdirectory(${PROJECT_SOURCE_DIR}/benchmark)

# Targets: tst_* core tests (excluded from normal builds, run with CTest)
if(NOT ANDROID AND NOT EMSCRIPTEN)
    enable_testing()
    add_subdirectory(${PROJECT_SOURCE_DIR}/test)
endif()

if(BEDROCKMAP_BUILD_GUI)
    include(cmake/Quick.cmake)
endif()

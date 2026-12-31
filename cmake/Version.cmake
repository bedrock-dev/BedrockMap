set(BEDROCKMAP_VERSION_SUFFIX "-beta1" CACHE STRING "Optional BedrockMap version suffix, e.g. -beta2")
set(BEDROCKMAP_VERSION "${PROJECT_VERSION}${BEDROCKMAP_VERSION_SUFFIX}")
option(BEDROCKMAP_DEVELOPMENT_BUILD "Show the Android development build label" OFF)
set(BEDROCKMAP_DEVELOPMENT_TAG "" CACHE STRING "Optional development build tag, e.g. vulkan")

# Short commit hash shown in version/about text; resolved at configure time.
execute_process(
    COMMAND git rev-parse --short=7 HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT GIT_COMMIT_HASH)
    set(GIT_COMMIT_HASH "unknown")
endif()
message(STATUS "Git commit hash: ${GIT_COMMIT_HASH}")

# Keep changing version strings out of shared precompiled headers and consumers.
set_property(SOURCE src/base/config.cpp src/quick/main.cpp src/cli/main.cpp
    APPEND PROPERTY COMPILE_DEFINITIONS BEDROCKMAP_VERSION="${BEDROCKMAP_VERSION}")
set_property(SOURCE src/base/config.cpp src/quick/main.cpp
    APPEND PROPERTY COMPILE_DEFINITIONS GIT_COMMIT_HASH="${GIT_COMMIT_HASH}")

if(NOT BEDROCKMAP_DEVELOPMENT_TAG STREQUAL "")
    if(NOT BEDROCKMAP_DEVELOPMENT_TAG MATCHES "^[A-Za-z0-9._-]+$")
        message(FATAL_ERROR "Use letters, digits, dots, underscores or hyphens for BEDROCKMAP_DEVELOPMENT_TAG")
    endif()
    set_property(SOURCE src/quick/main.cpp
        APPEND PROPERTY COMPILE_DEFINITIONS BEDROCKMAP_DEVELOPMENT_TAG="${BEDROCKMAP_DEVELOPMENT_TAG}")
endif()
if(ANDROID AND BEDROCKMAP_DEVELOPMENT_BUILD)
    set_property(SOURCE src/quick/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS BEDROCKMAP_DEVELOPMENT_BUILD)
endif()

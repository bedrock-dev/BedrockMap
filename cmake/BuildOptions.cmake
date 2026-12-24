# Platform: Windows / MinGW
# OFF by default: -g1 keeps crash-handler backtraces symbolized without the
# ~90MB of full debug info. ON gives full -g for gdb local-variable debugging.
option(BEDROCKMAP_FULL_DEBUG "Build with full -g debug info (for gdb)" OFF)
option(BEDROCKMAP_USE_PCH "Precompile common headers for MinGW desktop builds" ON)
option(BEDROCKMAP_USE_LLD "Prefer LLD for MinGW Debug executables when available" ON)

if(MINGW AND BEDROCKMAP_USE_LLD AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    find_program(BEDROCKMAP_LLD ld.lld)
    if(BEDROCKMAP_LLD AND EXISTS "${BEDROCKMAP_LLD}")
        include(CheckCXXSourceCompiles)
        include(CMakePushCheckState)
        cmake_push_check_state(RESET)
        set(CMAKE_REQUIRED_LINK_OPTIONS -fuse-ld=lld)
        check_cxx_source_compiles("int main() { return 0; }" BEDROCKMAP_CAN_LINK_LLD)
        cmake_pop_check_state()
        if(BEDROCKMAP_CAN_LINK_LLD)
            set(_debug_linker "$<$<CONFIG:Debug>:-fuse-ld=lld>")
        endif()
    endif()
endif()

function(bedrockmap_configure_target target)
    cmake_parse_arguments(BM "CLI" "" "PCH" ${ARGN})
    if(NOT BM_CLI)
        target_compile_definitions(${target} PRIVATE "$<$<CONFIG:Release,MinSizeRel>:QT_NO_DEBUG_OUTPUT>")
        if(MINGW AND BEDROCKMAP_USE_PCH)
            target_precompile_headers(${target} PRIVATE
                <algorithm> <memory> <vector> <unordered_map> <optional>
                <QObject> <QString> <QByteArray> <QHash> <QImage> <QDebug>
                ${BM_PCH})
        endif()
    endif()

    if(WIN32 AND MINGW)
        set(debug_flag -g1)
        if(BEDROCKMAP_FULL_DEBUG)
            set(debug_flag -g)
        endif()
        if(BM_CLI)
            set(debug_flag "$<$<CONFIG:Debug>:${debug_flag}>")
        endif()
        target_compile_options(${target} PRIVATE ${debug_flag} -fno-omit-frame-pointer)
        get_target_property(kind ${target} TYPE)
        if(kind STREQUAL "EXECUTABLE" AND _debug_linker)
            target_link_options(${target} PRIVATE ${_debug_linker})
        endif()
    endif()
endfunction()

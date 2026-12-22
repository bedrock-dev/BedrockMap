# BedrockMapCore tests. Each tst_*.cpp is a standalone Qt Test executable run
# by CTest. The targets are excluded from the default build; build them with
# the BedrockMapTests target (scripts/run_test.ps1 does this).
find_package(Qt6 REQUIRED COMPONENTS Test)

add_custom_target(BedrockMapTests)

add_library(BedrockMapTestSupport STATIC EXCLUDE_FROM_ALL support/testworld.cpp)
target_include_directories(BedrockMapTestSupport PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(BedrockMapTestSupport PUBLIC BedrockMapCore)

# Helper that crashes on purpose; tst_crashhandler checks its report.
add_executable(crash_helper EXCLUDE_FROM_ALL helpers/crash_helper.cpp)
target_link_libraries(crash_helper PRIVATE BedrockMapCore)
if(WIN32 AND MINGW)
    # Match the line tables shipped in the Windows release executable.
    target_compile_options(crash_helper PRIVATE -g1 -fno-omit-frame-pointer)
endif()

file(GLOB BEDROCKMAP_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tst_*.cpp")

foreach(test_source IN LISTS BEDROCKMAP_TEST_SOURCES)
    get_filename_component(test_name "${test_source}" NAME_WE)
    add_executable(${test_name} EXCLUDE_FROM_ALL "${test_source}")
    target_include_directories(${test_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(${test_name} PRIVATE BEDROCKMAP_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    target_link_libraries(${test_name} PRIVATE BedrockMapTestSupport BedrockMapWorkspace Qt6::Test)
    add_dependencies(BedrockMapTests ${test_name})
    if(test_name STREQUAL "tst_crashhandler")
        add_dependencies(${test_name} crash_helper)
        target_compile_definitions(${test_name} PRIVATE BEDROCKMAP_CRASH_HELPER="$<TARGET_FILE:crash_helper>")
    endif()

    # Qt's plain-text logger prints nothing when stdout is a pipe on Windows,
    # which is how CTest captures output. TAP output is unaffected.
    add_test(NAME ${test_name} COMMAND ${test_name} -o -,tap)
    # Tests never need a display; offscreen keeps Qt Gui usable headless.
    set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()

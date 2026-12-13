# libbacktrace (BSD 3-Clause, https://github.com/ianlancetaylor/libbacktrace),
# limited to the PE/COFF reader used by the Windows crash handler.
# Upstream revision: 0b9b49cf4a2c9229fc052d6716e1528b2f23e91a.
# config.h and backtrace-supported.h were generated for x86_64-w64-mingw32.
add_library(backtrace STATIC
    alloc.c
    atomic.c
    backtrace.c
    dwarf.c
    fileline.c
    pecoff.c
    posix.c
    print.c
    read.c
    simple.c
    sort.c
    state.c
)
set_target_properties(backtrace PROPERTIES C_STANDARD 99 C_EXTENSIONS ON)
target_compile_definitions(backtrace PRIVATE HAVE_CONFIG_H)
target_compile_options(backtrace PRIVATE -funwind-tables -O2 -w)
target_include_directories(backtrace PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

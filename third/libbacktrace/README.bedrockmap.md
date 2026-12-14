# libbacktrace for BedrockMap

Source: https://github.com/ianlancetaylor/libbacktrace
Commit: 0b9b49cf4a2c9229fc052d6716e1528b2f23e91a (2026-09-03)
License: BSD 3-Clause, see `LICENSE`.

Only the files needed to read DWARF from a PE/COFF executable are kept. The
Windows crash handler (`src/base/platform.cpp`) uses `backtrace_create_state`
and `backtrace_pcinfo`; stack unwinding itself uses `RtlVirtualUnwind`.

`config.h` and `backtrace-supported.h` are generated files. To update:

1. Clone the upstream repository at the new commit.
2. In a POSIX-compatible shell, with Qt's MinGW (`Tools/mingw1310_64/bin`) first on PATH, run
   `<src>/configure --host=x86_64-w64-mingw32 CC=gcc --disable-shared --enable-static`
   in an empty build directory, then `make libbacktrace.la`.
3. Copy the `.c` files listed in `CMakeLists.txt`, `backtrace.h`, `internal.h`,
   `filenames.h` and `LICENSE` from the source, and `config.h` and
   `backtrace-supported.h` from the build directory.

The generated `config.h` defines `HAVE_ZLIB`, but none of the kept files use it.

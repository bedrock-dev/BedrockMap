// Crashes on purpose so tst_crashhandler can check the crash report.
#include <cstring>

#include "base/platform.h"

namespace {
    [[gnu::noinline]] void bedrockmapCrashHelperFault(int* target) {
        *target = 42;  // Access violation when target is null.
    }

    [[gnu::noinline]] void bedrockmapCrashHelperCaller(int* target) {
        bedrockmapCrashHelperFault(target);
        asm volatile("");  // Keep this frame from becoming a tail call.
    }
}  // namespace

int main(int argc, char** argv) {
    platform::installCrashHandler();
    if (argc > 1 && std::strcmp(argv[1], "--no-crash") == 0) return 0;
    int* volatile target = nullptr;
    bedrockmapCrashHelperCaller(target);
    return 0;
}

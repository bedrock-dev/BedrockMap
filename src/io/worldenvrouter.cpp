#include "io/worldenvrouter.h"

#include "io/privilegedenv.h"
#include "io/vfs.h"

namespace io {
    std::shared_ptr<WorldFileEnv> makeWorldEnv(const QString& worldPath) {
        switch (localAccess(worldPath)) {
            case LocalAccess::Direct:
                return std::make_shared<LocalEnv>();
            case LocalAccess::Privileged:
#ifdef Q_OS_ANDROID
                return std::make_shared<PrivilegedEnv>();
#else
                break;
#endif
            case LocalAccess::Unavailable:
                break;
        }
        return {};
    }
}  // namespace io

#ifndef BEDROCKMAP_IO_WORLDENVROUTER_H
#define BEDROCKMAP_IO_WORLDENVROUTER_H

#include <QString>
#include <memory>

#include "io/localenv.h"

namespace io {
    /// Chooses the LevelDB Env for a world directory with the same rule the VFS
    /// uses for ordinary files (io::localAccess). Returns null when the world is
    /// on a privileged path and Shizuku is not authorized and running.
    /// May block while the service binds; call it from a worker thread.
    [[nodiscard]] std::shared_ptr<WorldFileEnv> makeWorldEnv(const QString& worldPath);
}  // namespace io

#endif  // BEDROCKMAP_IO_WORLDENVROUTER_H

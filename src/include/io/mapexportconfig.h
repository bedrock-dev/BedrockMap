#pragma once

#include <QUrl>

#include "render/renderstyle.h"

namespace io::MapExportConfig {
    [[nodiscard]] QString loadStyle(const QUrl& file, RenderStyle& output);
}  // namespace io::MapExportConfig

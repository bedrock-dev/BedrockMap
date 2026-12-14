#ifndef BEDROCKMAP_IO_DOCUMENTIO_H
#define BEDROCKMAP_IO_DOCUMENTIO_H

#include "io/vfs.h"

class QImage;

/// Document formats and identity. Filesystem operations use io::fileSystem().
namespace io::DocumentIo {
    using io::canonicalLocalPath;
    [[nodiscard]] QString writeBytes(const QUrl& url, const QByteArray& bytes, const WriteOptions& options = {});
    [[nodiscard]] QString writePng(const QUrl& url, const QImage& image);
    [[nodiscard]] bool hasZipSignature(const QUrl& url);
    [[nodiscard]] bool requiresSaveAs(const QUrl& url);
    [[nodiscard]] QString identifier(const QUrl& url);
}  // namespace io::DocumentIo

#endif  // BEDROCKMAP_IO_DOCUMENTIO_H

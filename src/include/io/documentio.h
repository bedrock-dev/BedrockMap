#ifndef BEDROCKMAP_IO_DOCUMENTIO_H
#define BEDROCKMAP_IO_DOCUMENTIO_H

#include <QImage>
#include <atomic>
#include <functional>

#include "io/vfs.h"

/// Document formats and identity. Filesystem operations use io::fileSystem().
namespace io::DocumentIo {
    using io::canonicalLocalPath;
    [[nodiscard]] QString writeBytes(const QUrl& url, const QByteArray& bytes, const WriteOptions& options = {});
    struct PngTimings {
        qint64 encodeNs{}, writeNs{}, waitNs{};
    };
    [[nodiscard]] QString writePng(const QUrl& url, const QImage& image, PngTimings* timings = nullptr);
    enum class PngFilter { Adaptive, Up };
    /// Pull full-width RGBA strips on the encoder thread until all rows have been written.
    [[nodiscard]] QString writePngStrips(const QUrl& url, QSize size, const std::function<QImage()>& next, const std::atomic_bool& cancel,
                                         PngFilter filter = PngFilter::Adaptive, PngTimings* timings = nullptr);
    [[nodiscard]] bool hasZipSignature(const QUrl& url);
    [[nodiscard]] bool requiresSaveAs(const QUrl& url);
    [[nodiscard]] QString identifier(const QUrl& url);
}  // namespace io::DocumentIo

#endif  // BEDROCKMAP_IO_DOCUMENTIO_H

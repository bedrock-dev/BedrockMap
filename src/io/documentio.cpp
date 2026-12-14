#include "io/documentio.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QImage>
#include <QImageWriter>

namespace io {
    QString DocumentIo::writeBytes(const QUrl& url, const QByteArray& bytes, const WriteOptions& options) {
        return fileSystem().writeStream(
            url, [&bytes](QIODevice& device) { return device.write(bytes) == bytes.size() ? QString() : device.errorString(); }, options);
    }

    QString DocumentIo::writePng(const QUrl& url, const QImage& image) {
        if (url.isEmpty() || image.isNull()) return QCoreApplication::translate("DocumentIo", "The image or destination is invalid.");
        return fileSystem().writeStream(url, [&image](QIODevice& device) {
            QImageWriter writer(&device, "PNG");
            return writer.write(image) ? QString() : writer.errorString();
        });
    }

    bool DocumentIo::hasZipSignature(const QUrl& url) {
        QByteArray header;
        const QString error = fileSystem().readStream(url, [&header](QIODevice& device) {
            header = device.read(4);
            return QString{};
        });
        if (!error.isEmpty()) return false;
        return header.startsWith(QByteArrayLiteral("PK\x03\x04")) || header.startsWith(QByteArrayLiteral("PK\x05\x06")) ||
               header.startsWith(QByteArrayLiteral("PK\x07\x08"));
    }

    bool DocumentIo::requiresSaveAs(const QUrl& url) { return url.isEmpty() || fileSystem().requiresSaveAs(url); }

    QString DocumentIo::identifier(const QUrl& url) {
        if (url.isEmpty()) return {};
        const QString text = url.toString(QUrl::FullyEncoded);
#ifdef Q_OS_WIN
        const bool drivePath = text.size() >= 2 && text.at(0).isLetter() && text.at(1) == QLatin1Char(':');
#else
        const bool drivePath = false;
#endif
        if (!url.isLocalFile() && !url.scheme().isEmpty() && !drivePath) return text;
        return io::canonicalLocalPath(url);
    }

}  // namespace io

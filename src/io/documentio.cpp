#include "io/documentio.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QImage>
#ifdef BEDROCKMAP_QT_PNG
#include <QtPng/png.h>
#else
#include <png.h>
#endif

namespace io {
    QString DocumentIo::writeBytes(const QUrl& url, const QByteArray& bytes, const WriteOptions& options) {
        return fileSystem().writeStream(
            url, [&bytes](QIODevice& device) { return device.write(bytes) == bytes.size() ? QString() : device.errorString(); }, options);
    }

    namespace {
        // Forward writes without buffering or changing the PNG compression path.
        class TimedOutput final : public QIODevice {
           public:
            explicit TimedOutput(QIODevice& target) : target_(target) { open(WriteOnly | Unbuffered); }
            bool isSequential() const override { return true; }
            qint64 writeNs{};

           private:
            qint64 readData(char*, qint64) override { return -1; }
            qint64 writeData(const char* data, qint64 count) override {
                QElapsedTimer timer;
                timer.start();
                const auto written = target_.write(data, count);
                writeNs += timer.nsecsElapsed();
                if (written < 0) setErrorString(target_.errorString());
                return written;
            }
            QIODevice& target_;
        };

        QString writeImage(const QUrl& url, DocumentIo::PngTimings* timings, const StreamWriter& encode) {
            if (!timings) return fileSystem().writeStream(url, encode);
            *timings = {};
            QElapsedTimer total;
            total.start();
            auto error = fileSystem().writeStream(url, [&](QIODevice& device) {
                TimedOutput output(device);
                QElapsedTimer active;
                active.start();
                auto result = encode(output);
                timings->encodeNs = active.nsecsElapsed() - output.writeNs - timings->waitNs;
                return result;
            });
            // Include opening and committing the file, excluding producer stalls.
            timings->writeNs = total.nsecsElapsed() - timings->encodeNs - timings->waitNs;
            return error;
        }
    }  // namespace

    QString DocumentIo::writePng(const QUrl& url, const QImage& image, PngTimings* timings) {
        if (url.isEmpty() || image.isNull()) return QCoreApplication::translate("DocumentIo", "The image or destination is invalid.");
        // Parent tiles use premultiplied alpha. PNG stores straight RGBA.
        const auto rgba = image.convertToFormat(QImage::Format_RGBA8888);
        const std::atomic_bool cancel{false};
        return writePngStrips(url, image.size(), [&rgba] { return rgba; }, cancel, PngFilter::Up, timings);
    }

    namespace {
        using DocumentIo::PngFilter;
        void writeBytesToDevice(png_structp png, png_bytep data, png_size_t count) {
            auto* out = static_cast<QIODevice*>(png_get_io_ptr(png));
            if (out->write(reinterpret_cast<const char*>(data), qint64(count)) != qint64(count)) png_error(png, "PNG write failed");
        }

        // Keep libpng's longjmp boundary inside a function with only trivial locals.
        bool encodeRows(png_structp png, png_infop info, QIODevice* device, QSize size, const QImage* strip, bool last,
                        const std::atomic_bool& cancel, PngFilter filter) {
            if (setjmp(png_jmpbuf(png))) return false;
            if (!strip) {
#ifdef PNG_SET_USER_LIMITS_SUPPORTED
                png_set_user_limits(png, size.width(), size.height());
#endif
                png_set_write_fn(png, device, writeBytesToDevice, nullptr);
                png_set_IHDR(png, info, size.width(), size.height(), 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                             PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
                if (filter == PngFilter::Up) png_set_filter(png, PNG_FILTER_TYPE_BASE, PNG_FILTER_UP);
                png_set_compression_level(png, 3);
                png_write_info(png, info);
                return true;
            }
            for (int y = 0; y < strip->height(); ++y) {
                if (cancel) return false;
                png_write_row(png, strip->constScanLine(y));
            }
            if (last) png_write_end(png, info);
            return true;
        }

        struct PngStream {
            png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
            png_infop info = png ? png_create_info_struct(png) : nullptr;
            ~PngStream() {
                if (png) png_destroy_write_struct(&png, &info);
            }
        };
    }  // namespace

    QString DocumentIo::writePngStrips(const QUrl& url, QSize size, const std::function<QImage()>& next, const std::atomic_bool& cancel,
                                       PngFilter filter, PngTimings* timings) {
        return writeImage(url, timings, [&](QIODevice& device) -> QString {
            const auto error = QCoreApplication::translate("DocumentIo", "Could not write the PNG image.");
            PngStream stream;
            if (size.isEmpty() || !stream.info || !encodeRows(stream.png, stream.info, &device, size, nullptr, false, cancel, filter))
                return error;
            int remaining = size.height();
            while (remaining > 0) {
                QElapsedTimer wait;
                if (timings) wait.start();
                const QImage strip = next();
                if (timings) timings->waitNs += wait.nsecsElapsed();
                if (strip.isNull() || strip.width() != size.width() || strip.height() > remaining ||
                    strip.format() != QImage::Format_RGBA8888)
                    return error;
                remaining -= strip.height();
                if (!encodeRows(stream.png, stream.info, &device, size, &strip, remaining == 0, cancel, filter) || cancel) return error;
            }
            return {};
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

#include "base/byteformat.h"

namespace byte_format {
    QString size(std::uint64_t bytes) {
        constexpr double KIB = 1024.0;
        constexpr double MIB = KIB * 1024.0;
        constexpr double GIB = MIB * 1024.0;
        if (bytes < KIB) return QStringLiteral("%1 B").arg(bytes);
        if (bytes < MIB) return QStringLiteral("%1 KB").arg(QString::number(bytes / KIB, 'f', 1));
        if (bytes < GIB) return QStringLiteral("%1 MB").arg(QString::number(bytes / MIB, 'f', 1));
        return QStringLiteral("%1 GB").arg(QString::number(bytes / GIB, 'f', 1));
    }

    std::string hex(std::string_view bytes, bool uppercase, char separator) {
        const char* digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
        std::string text;
        text.reserve(bytes.size() * (separator ? 3 : 2));
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            if (separator && i != 0) text.push_back(separator);
            const auto byte = static_cast<unsigned char>(bytes[i]);
            text.push_back(digits[byte >> 4]);
            text.push_back(digits[byte & 0x0f]);
        }
        return text;
    }

    std::optional<QByteArray> parseHex(const QString& text) {
        QByteArray compact;
        compact.reserve(text.size());
        for (const QChar ch : text) {
            if (ch.isSpace()) continue;
            if (!ch.isLetterOrNumber() || ch.unicode() > 0x7f) return std::nullopt;
            compact.append(static_cast<char>(ch.unicode()));
        }
        if (compact.isEmpty() || compact.size() % 2 != 0) return std::nullopt;
        const QByteArray bytes = QByteArray::fromHex(compact);
        // fromHex() silently skips invalid digits; reject any loss.
        if (bytes.size() * 2 != compact.size()) return std::nullopt;
        return bytes;
    }
}  // namespace byte_format

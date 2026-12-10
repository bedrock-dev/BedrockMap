#ifndef BEDROCKMAP_BYTEFORMAT_H
#define BEDROCKMAP_BYTEFORMAT_H

#include <QByteArray>
#include <QString>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Text forms of raw bytes shared by the data management views.
namespace byte_format {
    /// Human-readable size such as "512 B" or "1.5 MB".
    [[nodiscard]] QString size(std::uint64_t bytes);

    /// Hex digits for every byte, e.g. "2B 3A". A null separator joins the
    /// digits without spacing.
    [[nodiscard]] std::string hex(std::string_view bytes, bool uppercase = true, char separator = ' ');

    /// Parses hex byte pairs, ignoring whitespace. This is the inverse of
    /// hex(): it accepts its output. Returns nullopt for empty or invalid input.
    [[nodiscard]] std::optional<QByteArray> parseHex(const QString& text);
}  // namespace byte_format

#endif  // BEDROCKMAP_BYTEFORMAT_H

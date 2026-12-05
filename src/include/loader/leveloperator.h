#ifndef BEDROCKMAP_LEVELOPERATOR_H
#define BEDROCKMAP_LEVELOPERATOR_H

#include <QString>
#include <QUrl>

namespace bl {
    class level_dat;
}

/// File operations for complete worlds, including import into internal storage.
class LevelOperator {
   public:
    LevelOperator() = delete;

    /// Resolves a readable internal destination from the display name and the
    /// first eight SHA-256 hex characters of a normalized path or content URI.
    [[nodiscard]] static QString targetForSource(const QString& source, const QString& display_name);

    /// True only for a real direct child directory of the app's worlds folder.
    [[nodiscard]] static bool isInternalWorld(const QString& path);

    /// Permanently removes an internal world on a worker; returns an error or
    /// an empty string on success. The caller must first ensure it is closed.
    [[nodiscard]] static QString deleteInternalWorld(const QString& path);

    /// Checks for a readable, parseable level.dat and the db directory through the VFS.
    /// Does not open LevelDB or traverse the world's files.
    [[nodiscard]] static bool isCompleteWorld(const QString& path);

    /// Takes and releases the world's LevelDB lock through the Env LevelDB will
    /// use, and reports whether that failed because write access is denied.
    /// Other failures (missing access, lock held) return false so the normal
    /// open reports them. May block; call it from a worker thread.
    [[nodiscard]] static bool isWriteDenied(const QString& path);

    /// Validates a world directory and parses level.dat through the VFS.
    [[nodiscard]] static bool loadLevelDat(const QString& path, bl::level_dat& dat);

    /// Copies a SAF tree to a temporary directory, validates it, then publishes to target.
    /// Call on a worker with a target from targetForSource(); existing targets
    /// are never replaced. Returns an empty string on success or an error.
    [[nodiscard]] static QString copyToInternal(const QUrl& source, const QString& target);

    /// Extracts a .mcworld ZIP to staging and publishes it on success. Existing
    /// complete targets are never replaced; staging is discarded on failure.
    [[nodiscard]] static QString extractToInternal(const QUrl& source, const QString& target);

    /// Packages a trusted, complete, closed world as a .mcworld ZIP on a worker.
    /// Destination may be a local path or Android content URI. Returns an error
    /// or empty on success; callers are responsible for validating the source.
    [[nodiscard]] static QString exportMcworld(const QString& source, const QUrl& destination);

    /// Copies a trusted, complete, closed world directly into an existing folder
    /// on a worker. Existing names are replaced while unrelated destination
    /// entries remain. Callers are responsible for validating the source.
    [[nodiscard]] static QString exportFolder(const QString& source, const QUrl& destination);
};

#endif  // BEDROCKMAP_LEVELOPERATOR_H

#ifndef BEDROCKMAP_TESTSUPPORT_H
#define BEDROCKMAP_TESTSUPPORT_H

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QUrl>

#include "loader/leveloperator.h"
#include "support/testworld.h"

/// Helpers shared by the BedrockMapCore tests.
namespace testsupport {

    /// Absolute path of a file under the repository root.
    inline QString sourcePath(const QString& relative) { return QDir(QStringLiteral(BEDROCKMAP_SOURCE_DIR)).filePath(relative); }

    /// Absolute path of a bedrock-level test data file, e.g. "mcstructures/test.mcstructure".
    inline QString levelDataPath(const QString& relative) { return sourcePath(QStringLiteral("bedrock-level/tests/data/") + relative); }

    /// Copies a fixture file into `dir` and returns the copy's path, or an empty
    /// string when the fixture is missing or cannot be copied.
    inline QString copyFixture(const QString& fixture, const QTemporaryDir& dir) {
        if (!dir.isValid() || !QFileInfo::exists(fixture)) return {};
        const QString target = dir.filePath(QFileInfo(fixture).fileName());
        return QFile::copy(fixture, target) ? target : QString{};
    }

    /// Extracts the generated world into `dir/name` with the application's own
    /// import code. Returns the world path, or an empty string with `error` set.
    inline QString extractFixtureWorld(const QTemporaryDir& dir, QString* error = nullptr, const QString& name = QStringLiteral("world")) {
        const QString target = dir.filePath(name);
        QString message;
        if (!dir.isValid()) {
            message = QStringLiteral("Temporary directory is not available.");
        } else if (const QString archive = fixtureWorldArchive(&message); !archive.isEmpty()) {
            message = LevelOperator::extractToInternal(QUrl::fromLocalFile(archive), target);
        }
        if (error) *error = message;
        return message.isEmpty() ? target : QString{};
    }

    /// Removes the per-test application data, config and cache directories so
    /// every test program starts from defaults.
    inline void clearAppData() {
        for (const auto location : {QStandardPaths::AppLocalDataLocation, QStandardPaths::AppConfigLocation, QStandardPaths::CacheLocation}) {
            const QString path = QStandardPaths::writableLocation(location);
            if (!path.isEmpty()) QDir(path).removeRecursively();
        }
    }

}  // namespace testsupport

/// Redirects QStandardPaths to the Qt test locations before any test code
/// runs, so tests never read or write the user's real settings. Each test
/// program has one translation unit, so this registers once.
static void bedrockmapIsolateTestAppData() {
    QStandardPaths::setTestModeEnabled(true);
    testsupport::clearAppData();
}
Q_COREAPP_STARTUP_FUNCTION(bedrockmapIsolateTestAppData)

#endif  // BEDROCKMAP_TESTSUPPORT_H

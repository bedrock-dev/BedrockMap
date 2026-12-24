#include "loader/recentworldstore.h"

#include <QFileInfo>
#include <QSettings>

#include "base/apppaths.h"
#include "io/vfs.h"
#include "loguru/loguru.hpp"

RecentWorldStore::RecentWorldStore() : file_path_(app_paths::recentFile()) { load(); }

void RecentWorldStore::add(const QString& path) {
    const QString target = io::canonicalLocalPath(path);
    if (target.isEmpty()) return;
    paths_.removeAll(target);
    paths_.prepend(target);
    while (paths_.size() > MaxHistory) paths_.removeLast();
}

bool RecentWorldStore::isMissing(const QString& path) {
    // An inaccessible parent is not evidence that the world was deleted.
    const auto world = io::fileSystem().stat(QUrl::fromLocalFile(path));
    if (!world.ok() || world.info.exists) return false;
    const auto parent = io::fileSystem().stat(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
    return parent.ok() && parent.info.exists && parent.info.isDirectory;
}

int RecentWorldStore::pruneMissing() {
    QStringList missing;
    for (const auto& path : paths_) {
        if (isMissing(path)) missing.append(path);
    }
    return removeConfirmedMissing(missing);
}

int RecentWorldStore::removeConfirmedMissing(const QStringList& paths) {
    const auto before = paths_.size();
    for (const auto& path : paths) paths_.removeAll(path);
    if (paths_.size() != before) save();
    return before - paths_.size();
}

void RecentWorldStore::load() {
    paths_.clear();
    QSettings settings(file_path_, QSettings::IniFormat);
    const int size = settings.beginReadArray(QStringLiteral("RecentWorlds"));
    for (int i = 0; i < size; ++i) {
        settings.setArrayIndex(i);
        // Paths are canonicalized on insertion. Avoid probing storage during startup.
        const QString path = io::resolveLocalPath(settings.value(QStringLiteral("path")).toString());
        if (path.isEmpty()) continue;
        if (!paths_.contains(path) && paths_.size() < MaxHistory) paths_.append(path);
    }
    settings.endArray();
}

void RecentWorldStore::save() const {
    QSettings settings(file_path_, QSettings::IniFormat);
    settings.remove(QStringLiteral("RecentWorlds"));
    settings.beginWriteArray(QStringLiteral("RecentWorlds"));
    for (int i = 0; i < paths_.size(); ++i) {
        settings.setArrayIndex(i);
        settings.setValue(QStringLiteral("path"), paths_.at(i));
    }
    settings.endArray();
    settings.sync();
    if (settings.status() != QSettings::NoError) LOG_F(WARNING, "RecentWorldStore: cannot write %s", file_path_.toStdString().c_str());
}

#pragma once

#include <QStringList>

class RecentWorldStore final {
   public:
    static constexpr int MaxHistory = 10;
    RecentWorldStore();
    void add(const QString& path);
    [[nodiscard]] QStringList paths() const { return paths_; }
    // Filesystem checks may wait for Android's privileged file service.
    [[nodiscard]] static bool isMissing(const QString& path);
    int removeConfirmedMissing(const QStringList& paths);
    int pruneMissing();
    void load();
    void save() const;

   private:
    QString file_path_;
    QStringList paths_;
};

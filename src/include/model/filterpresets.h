#pragma once

#include <QMap>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

#include "loader/mapfilter.h"

class FilterPresets final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList names READ names NOTIFY changed)
    Q_PROPERTY(QString loadError READ loadError CONSTANT)

   public:
    FilterPresets();
    [[nodiscard]] QStringList names() const { return QStringList{QStringLiteral("default")} + presets_.keys(); }
    [[nodiscard]] QString loadError() const { return load_error_; }
    Q_INVOKABLE QVariantMap rules(const QString& name) const;
    Q_INVOKABLE QString matchingName(const QVariantMap& rules) const;
    Q_INVOKABLE QString createPreset(const QString& name, const QVariantMap& rules);
    Q_INVOKABLE QString save(const QString& name, const QVariantMap& rules);
    Q_INVOKABLE QString remove(const QString& name);

   signals:
    void changed();

   private:
    using Entries = QMap<QString, MapFilter>;
    QString commit(const Entries& presets);
    Entries presets_;
    QString load_error_;
};

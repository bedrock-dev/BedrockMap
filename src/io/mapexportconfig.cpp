#include "io/mapexportconfig.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <climits>
#include <cmath>
#include <type_traits>

#include "io/vfs.h"
#include "json/json.hpp"

namespace {
    struct ConfigError {
        QString message;
    };

    // Reading consumes keys so a misspelled setting cannot silently use a default.
    struct Fields {
        QString path;
        nlohmann::json data;
        [[noreturn]] void fail(QString key) const {
            throw ConfigError{QCoreApplication::translate("MapExportConfig", "Missing or invalid setting at %1.")
                                  .arg(key.isEmpty() ? path : path + "." + key)};
        }
        void finish() const {
            if (!data.empty())
                throw ConfigError{QCoreApplication::translate("MapExportConfig", "Unknown setting at %1.")
                                      .arg(path + "." + QString::fromStdString(data.begin().key()))};
        }
        template <class T>
        void field(QString key, T& v) {
            auto it = data.find(key.toStdString());
            if (it == data.end()) return;
            auto value = std::move(*it);
            data.erase(it);
            if constexpr (std::is_same_v<T, bool>) {
                if (!value.is_boolean()) fail(key);
                v = value.get<bool>();
            } else if constexpr (std::is_same_v<T, QString>) {
                if (!value.is_string()) fail(key);
                v = QString::fromStdString(value.get<std::string>());
            } else {
                if (!value.is_number()) fail(key);
                if constexpr (std::is_same_v<T, int>) {
                    if (value < INT_MIN || value > INT_MAX || std::trunc(value.get<double>()) != value.get<double>()) fail(key);
                }
                v = value.get<T>();
            }
        }
        template <class T>
        void range(QString key, T& value, double lo, double hi) {
            field(key, value);
            if (!(value >= lo && value <= hi)) fail(key);
        }
        void object(QString key, auto visit) {
            auto it = data.find(key.toStdString());
            if (it == data.end()) return;
            auto value = std::move(*it);
            data.erase(it);
            if (!value.is_object()) fail(key);
            Fields child{path + "." + key, std::move(value)};
            visit(child);
            child.finish();
        }
        void color(QString key, QString& value) {
            field(key, value);
            static const QRegularExpression rgb("^#[0-9a-fA-F]{6}\\z");
            if (!rgb.match(value).hasMatch()) fail(key);
        }
    };

    void style(Fields& f, RenderStyle& s) {
        f.object("ao", [&](Fields& a) {
            a.range("strength", s.ao.strength, 0, 1);
            a.field("steps", s.ao.steps);
            if (s.ao.steps != RenderStyle::normalizeAoSteps(s.ao.steps)) a.fail("steps");
        });
        f.object("shadow", [&](Fields& a) {
            a.range("strength", s.shadow.strength, 0, 1);
            a.field("gaps", s.shadow.gaps);
            a.range("level", s.shadow.level, 0, 255);
            a.field("step", s.shadow.step);
            if (!QList<int>{4, 8, 16, 32}.contains(s.shadow.step)) a.fail("step");
        });
        f.object("bevel", [&](Fields& a) {
            a.range("strength", s.bevel.strength, 0, 1);
            a.range("width", s.bevel.width, .25, 2);
        });
        f.object("color", [&](Fields& a) {
            a.range("saturation", s.color.saturation, 0, 2);
            a.range("contrast", s.color.contrast, 0.5, 1.5);
            a.range("brightness", s.color.brightness, 0, 2);
            a.range("biomeBlendBlocks", s.color.biomeBlendBlocks, 0, 16);
        });
        f.object("grass", [&](Fields& a) {
            a.field("enabled", s.grass.enabled);
            a.range("base", s.grass.base, -128, 512);
            a.color("color", s.grass.color);
            a.range("range", s.grass.range, 1, 4096);
        });
        f.field("transparentWater", s.transparentWater);
        f.color("voidColor", s.voidColor);
        f.field("tileColorScheme", s.tileColorScheme);
        if (s.tileColorScheme != "dark" && s.tileColorScheme != "light") f.fail("tileColorScheme");
    }

}  // namespace

QString io::MapExportConfig::loadStyle(const QUrl& file, RenderStyle& output) {
    if (!file.isLocalFile()) return QCoreApplication::translate("MapExportConfig", "A local configuration file is required.");
    const auto bytes = fileSystem().readAll(file, 16 * 1024 * 1024);
    if (!bytes.ok()) return bytes.error;
    nlohmann::json doc;
    try {
        doc = nlohmann::json::parse(bytes.data.constBegin(), bytes.data.constEnd());
    } catch (const nlohmann::json::parse_error& e) {
        return QCoreApplication::translate("MapExportConfig", "Invalid JSON at byte %1 (%2).")
            .arg(e.byte - 1)
            .arg(QString::fromUtf8(e.what()));
    } catch (const nlohmann::json::exception& e) {
        return QString::fromUtf8(e.what());
    }
    if (!doc.is_object()) return QCoreApplication::translate("MapExportConfig", "Expected a JSON style object.");
    Fields root{"$", std::move(doc)};
    RenderStyle parsed;
    try {
        style(root, parsed);
        root.finish();
    } catch (const ConfigError& e) {
        return e.message;
    }
    output = std::move(parsed);
    return {};
}

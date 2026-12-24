#include "model/mapfilteroptions.h"

#include <QStringList>

namespace {
    std::unordered_set<std::string> stringSet(const QVariant& value, std::string (*normalize)(const std::string&)) {
        std::unordered_set<std::string> result;
        for (const auto& item : value.toList()) {
            const QString text = item.toString().trimmed();
            if (!text.isEmpty()) result.insert(normalize(text.toStdString()));
        }
        return result;
    }

    std::unordered_set<int> biomeSet(const QVariant& value) {
        std::unordered_set<int> result;
        for (const auto& item : value.toList()) {
            bool valid = false;
            const int biome = item.toInt(&valid);
            if (valid) result.insert(biome);
        }
        return result;
    }
}  // namespace

QVariantMap filter_options::toMap(const MapFilter& filter) {
    QStringList blocks;
    for (const auto& block : filter.blocks_list_) blocks.append(QString::fromStdString(MapFilter::shortName(block)));
    blocks.sort(Qt::CaseInsensitive);

    QStringList actors;
    for (const auto& actor : filter.actors_list_) actors.append(QString::fromStdString(actor));
    actors.sort(Qt::CaseInsensitive);

    QList<int> biomes;
    for (const int biome : filter.biomes_list_) biomes.append(biome);
    std::sort(biomes.begin(), biomes.end());
    QVariantList biome_values;
    for (const int biome : biomes) biome_values.append(biome);

    QVariantMap result;
    result.insert(QStringLiteral("blockBlackMode"), filter.block_black_mode_);
    result.insert(QStringLiteral("blockList"), blocks);
    result.insert(QStringLiteral("biomeBlackMode"), filter.biome_black_mode_);
    result.insert(QStringLiteral("biomeList"), biome_values);
    result.insert(QStringLiteral("actorBlackMode"), filter.actor_black_mode_);
    result.insert(QStringLiteral("actorList"), actors);
    result.insert(QStringLiteral("layerEnabled"), filter.enable_layer_);
    result.insert(QStringLiteral("layer"), filter.layer);
    return result;
}

MapFilter filter_options::fromMap(const QVariantMap& options) {
    MapFilter filter;
    filter.block_black_mode_ = options.value(QStringLiteral("blockBlackMode"), true).toBool();
    filter.blocks_list_ = stringSet(options.value(QStringLiteral("blockList")), MapFilter::blockName);
    filter.biome_black_mode_ = options.value(QStringLiteral("biomeBlackMode"), true).toBool();
    filter.biomes_list_ = biomeSet(options.value(QStringLiteral("biomeList")));
    filter.actor_black_mode_ = options.value(QStringLiteral("actorBlackMode"), true).toBool();
    filter.actors_list_ = stringSet(options.value(QStringLiteral("actorList")), MapFilter::shortName);
    filter.enable_layer_ = options.value(QStringLiteral("layerEnabled"), false).toBool();
    filter.layer = std::clamp(options.value(QStringLiteral("layer"), 64).toInt(), -64, 319);
    return filter;
}

#include "controller/globaldatacontroller.h"

#include <qurl.h>

#include <QCoreApplication>
#include <QtConcurrent>
#include <algorithm>
#include <tuple>
#include <utility>

#include "base/appcontext.h"
#include "controller/globalstructuresection.h"
#include "controller/nbtdocumentcontroller.h"
#include "global.h"
#include "loader/asynclevelloader.h"

NbtLevelDbPlan NbtLevelDbPlan::prepare(const std::vector<NbtDocumentRecord>& items, const QStringList& originalKeys,
                                       const NbtKeyResolver& resolveKey, bool dirty) {
    NbtLevelDbPlan plan;

    plan.prepared = true;
    plan.records.reserve(items.size());
    if (!dirty) {
        for (const auto& item : items) plan.records.push_back({item.id, item.revision, item.raw_key});
        return plan;
    }

    QSet<QString> current_keys;
    for (size_t index = 0; index < items.size(); ++index) {
        const auto& item = items[index];
        if (!item.root) {
            plan.records.push_back({item.id, item.revision, {}});
            continue;
        }
        QString key = item.raw_key;
        if (!item.persisted || key.isEmpty()) {
            if (!resolveKey) {
                plan.error =
                    QCoreApplication::translate("NbtDocumentController", "No LevelDB key rule is configured for record %1.").arg(index);
                return plan;
            }
            key = resolveKey(item.root.get(), static_cast<int>(index), key).trimmed();
            if (key.isEmpty()) {
                plan.error = QCoreApplication::translate("NbtDocumentController", "Cannot generate a LevelDB key for record %1.")
                                 .arg(item.label.isEmpty() ? QString::number(index) : item.label);
                return plan;
            }
        }
        if (current_keys.contains(key)) {
            plan.error = QCoreApplication::translate("NbtDocumentController", "Duplicate LevelDB key: %1.").arg(key);
            return plan;
        }
        current_keys.insert(key);
        plan.records.push_back({item.id, item.revision, key});
        if (item.modified || !item.persisted || item.raw_key.isEmpty()) {
            plan.changes[key.toStdString()] = item.root->serialize();
        }
    }
    for (const auto& key : originalKeys) {
        if (!key.isEmpty() && !current_keys.contains(key)) plan.changes[key.toStdString()] = {};
    }
    return plan;
}

namespace {

    NbtItemPresenter rootKeyPresenter(QString icon) {
        return [icon = std::move(icon)](const bl::nbt::compound_tag*, int, const QString& raw_key) {
            return NbtItemPresentation{raw_key, icon};
        };
    }

    QString keyTagText(const bl::nbt::abstract_tag* tag) {
        if (!tag) return {};
        if (const auto* value = tag->as<const bl::nbt::string_tag*>()) return QString::fromStdString(value->value).trimmed();
        if (const auto* value = tag->as<const bl::nbt::byte_tag*>()) return QString::number(value->value);
        if (const auto* value = tag->as<const bl::nbt::short_tag*>()) return QString::number(value->value);
        if (const auto* value = tag->as<const bl::nbt::int_tag*>()) return QString::number(value->value);
        if (const auto* value = tag->as<const bl::nbt::long_tag*>()) return QString::number(value->value);
        return {};
    }

    NbtKeyResolver playerKeyResolver() {
        return [](bl::nbt::compound_tag* root, int, const QString& existing) {
            if (existing == QStringLiteral("~local_player") || existing.startsWith(QStringLiteral("player_"))) return existing;
            const QString server_id = keyTagText(root->get_by_path("ServerId"));
            return server_id.startsWith(QStringLiteral("player_")) ? server_id : QString{};
        };
    }

    NbtKeyResolver mapKeyResolver() {
        return [](bl::nbt::compound_tag* root, int, const QString& existing) {
            if (existing.startsWith(QStringLiteral("map_"))) return existing;
            const QString map_id = keyTagText(root->get_by_path("mapId"));
            return map_id.isEmpty() ? QString{} : QStringLiteral("map_") + map_id;
        };
    }

    NbtKeyResolver otherKeyResolver() {
        return [](bl::nbt::compound_tag*, int, const QString& existing) {
            return !existing.isEmpty() && bl::global_key::is_other_key(existing.toStdString()) ? existing : QString{};
        };
    }
}  // namespace

GlobalNbtSection::GlobalNbtSection(GlobalNbtPolicy policy, std::vector<std::unique_ptr<bl::nbt::compound_tag>> roots,
                                   const QStringList& raw_keys, AppContext& context, QObject* parent)
    : GlobalDataSection(
          NbtKind, GlobalDataSectionInfo{policy.title, std::move(policy.shortLabel), std::move(policy.iconName), policy.showCount}, parent),
      document_(new NbtDocumentController(this)),
      context_(context) {
    document_->loadMemory(std::move(roots), raw_keys, title(), policy.presenter);
    document_->setReadOnly(policy.readOnly);
    document_->setClipboard(&context_.binaryClipboard());
    document_->setSingleRecord(policy.singleRecord);
    document_->setSingleRecordKey(std::move(policy.fixedKey));
    document_->setKeyResolver(std::move(policy.keyResolver));
    document_->setImportedRootInitializer(std::move(policy.importedRootInitializer));
    connect(document_, &NbtDocumentController::dirtyChanged, this, &GlobalDataSection::dirtyChanged);
    connect(document_, &NbtDocumentController::itemsChanged, this, &GlobalDataSection::countChanged);
    if (policy.mapPreview) enableMapPreview();
}

void GlobalNbtSection::enableMapPreview() {
    if (map_preview_) return;
    map_preview_ = std::make_unique<MapItemController>(document_);
    connect(document_, &NbtDocumentController::currentIndexChanged, this, &GlobalNbtSection::reloadMapPreview);
    connect(document_->treeModel(), &NbtTreeModel::documentChanged, this, &GlobalNbtSection::reloadMapPreview);
    reloadMapPreview();
}

void GlobalNbtSection::reloadMapPreview() {
    if (map_preview_) map_preview_->reload();
}

GlobalDataController::GlobalDataController(AppContext& context, QObject* parent) : QObject(parent), context_(context) {
    connect(&watcher_, &QFutureWatcher<void>::finished, this, [this] {
        if (stop_.load(std::memory_order_acquire) || !result_) return;
        publish(result_);
        result_.reset();
        loading_ = false;
        loaded_ = true;
        emit loadingChanged();
        emit loadedChanged();
    });
}

GlobalDataController::~GlobalDataController() { stopAndWait(); }

void GlobalDataController::clearSections() {
    sections_storage_.clear();
    level_dat_section_ = nullptr;
    sections_.clear();
    village_rects_.clear();
    emit sectionsChanged();
    emit dirtyChanged();
}

void GlobalDataController::start(AsyncLevelLoader* loader, bl::nbt::compound_tag* level_dat_root) {
    if (!loader || loading_) return;
    stopAndWait();
    stop_.store(false, std::memory_order_release);
    clearSections();
    level_dat_root_.reset(level_dat_root ? static_cast<bl::nbt::compound_tag*>(level_dat_root->copy()) : nullptr);
    result_ = std::make_shared<GlobalNBTLoadResult>();
    loading_ = true;
    loaded_ = false;
    error_.clear();
    emit loadingChanged();
    emit loadedChanged();
    emit errorChanged();
    watcher_.setFuture(QtConcurrent::run([loader, result = result_, stop = &stop_] {
        try {
            loader->loadGlobalData(*result, *stop);
        } catch (...) {
        }
    }));
}

QFuture<void> GlobalDataController::requestStop() {
    stop_.store(true, std::memory_order_release);
    return watcher_.future();
}

void GlobalDataController::stopAndWait() {
    requestStop().waitForFinished();
    result_.reset();
    loading_ = false;
}

GlobalNbtSection* GlobalDataController::appendGeneralSection(GlobalNbtPolicy policy,
                                                             const std::unordered_map<std::string, bl::nbt::compound_tag*>& data,
                                                             bool skip_portals) {
    std::vector<std::pair<std::string, bl::nbt::compound_tag*>> ordered;
    ordered.reserve(data.size());
    for (const auto& [key, tag] : data) {
        if (!tag || (skip_portals && key == "portals")) continue;
        ordered.emplace_back(key, tag);
    }
    std::sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<std::unique_ptr<bl::nbt::compound_tag>> roots;
    QStringList raw_keys;
    roots.reserve(ordered.size());
    raw_keys.reserve(static_cast<qsizetype>(ordered.size()));
    for (const auto& [key, tag] : ordered) {
        auto* copy = static_cast<bl::nbt::compound_tag*>(tag->copy());
        copy->set_key(key);
        roots.emplace_back(copy);
        raw_keys.append(QString::fromStdString(key));
    }
    return addSection(std::make_unique<GlobalNbtSection>(std::move(policy), std::move(roots), raw_keys, context_, this));
}

void GlobalDataController::registerSection(std::unique_ptr<GlobalDataSection> section) {
    connect(section.get(), &GlobalDataSection::dirtyChanged, this, &GlobalDataController::dirtyChanged);
    sections_storage_.push_back(std::move(section));
    sections_.push_back(QVariant::fromValue(static_cast<QObject*>(sections_storage_.back().get())));
}

void GlobalDataController::appendVillageSection(const GlobalNBTLoadResult& result) {
    struct VillageRecord {
        std::string display_key;
        std::string raw_key;
        const bl::nbt::compound_tag* tag;
        int dimension;
        bool is_info;
    };
    std::vector<VillageRecord> ordered;
    ordered.reserve(result.villageData.data().size());
    for (const auto& [raw_key, tag] : result.villageData.data()) {
        if (!tag) continue;
        const auto key = bl::village_key::parse(raw_key);
        auto display_key = std::to_string(key.dim) + "/" + key.uuid + "/" + bl::village_key::village_key_type_to_str(key.type);
        ordered.push_back({std::move(display_key), raw_key, tag, key.dim, key.type == bl::village_key::INFO});
    }
    std::sort(ordered.begin(), ordered.end(),
              [](const auto& a, const auto& b) { return std::tie(a.display_key, a.raw_key) < std::tie(b.display_key, b.raw_key); });
    std::vector<std::unique_ptr<bl::nbt::compound_tag>> roots;
    QStringList raw_keys;
    roots.reserve(ordered.size());
    raw_keys.reserve(static_cast<qsizetype>(ordered.size()));
    for (size_t index = 0; index < ordered.size(); ++index) {
        const auto& record = ordered[index];
        auto* copy = static_cast<bl::nbt::compound_tag*>(record.tag->copy());
        copy->set_key(record.display_key);
        roots.emplace_back(copy);
        raw_keys.append(QString::fromStdString(record.raw_key));
        // Keep distinct database rows editable while showing one rectangle per village.
        if (record.is_info && (index + 1 == ordered.size() || ordered[index + 1].display_key != record.display_key)) {
            appendVillageRect(*record.tag, record.dimension);
        }
    }
    GlobalNbtPolicy policy;
    policy.title = QStringLiteral("Villages");
    policy.shortLabel = QStringLiteral("V");
    policy.iconName = QStringLiteral("villager");
    policy.presenter = [](const bl::nbt::compound_tag*, int, const QString& raw_key) {
        QString label = raw_key;
        if (label.startsWith(QStringLiteral("VILLAGE_"))) label.remove(0, 8);
        const qsizetype separator = label.lastIndexOf(QLatin1Char('_'));
        QString icon = QStringLiteral("qrc:/bedrockmap/icons/village/info.png");
        if (separator >= 0) {
            const QString type = label.mid(separator + 1);
            const QString normalized = type.toLower();
            if (normalized == QStringLiteral("dwellers"))
                icon = QStringLiteral("qrc:/bedrockmap/icons/village/dwellers.png");
            else if (normalized == QStringLiteral("players"))
                icon = QStringLiteral("qrc:/bedrockmap/icons/village/players.png");
            else if (normalized == QStringLiteral("poi"))
                icon = QStringLiteral("qrc:/bedrockmap/icons/village/poi.png");
            label = label.left(separator) + QStringLiteral(" / ") + type;
        }
        return NbtItemPresentation{label, icon};
    };
    addSection(std::make_unique<GlobalNbtSection>(std::move(policy), std::move(roots), raw_keys, context_, this));
}

void GlobalDataController::appendLevelDatSection() {
    if (!level_dat_root_) return;
    std::vector<std::unique_ptr<bl::nbt::compound_tag>> roots;
    auto* copy = static_cast<bl::nbt::compound_tag*>(level_dat_root_->copy());
    copy->set_key("level.dat");
    roots.emplace_back(copy);
    GlobalNbtPolicy policy;
    policy.title = QStringLiteral("level.dat");
    policy.shortLabel = QStringLiteral("LD");
    policy.iconName = QStringLiteral("level_dat");
    policy.singleRecord = true;
    policy.showCount = false;
    policy.fixedKey = QStringLiteral("level.dat");
    level_dat_section_ =
        addSection(std::make_unique<GlobalNbtSection>(std::move(policy), std::move(roots), QStringList{"level.dat"}, context_, this));
}

void GlobalDataController::appendVillageRect(const bl::nbt::compound_tag& info, int dimension) {
    const auto* x0 = info.get("X0") ? info.get("X0")->as<const bl::nbt::int_tag*>() : nullptr;
    const auto* z0 = info.get("Z0") ? info.get("Z0")->as<const bl::nbt::int_tag*>() : nullptr;
    const auto* x1 = info.get("X1") ? info.get("X1")->as<const bl::nbt::int_tag*>() : nullptr;
    const auto* z1 = info.get("Z1") ? info.get("Z1")->as<const bl::nbt::int_tag*>() : nullptr;
    if (!x0 || !z0 || !x1 || !z1) return;

    const QColor outline(0, 223, 162, 255);
    QColor fill = outline;
    fill.setAlpha(30);
    village_rects_.push_back(OverlayRect{static_cast<float>(x0->value), static_cast<float>(z0->value), static_cast<float>(x1->value),
                                         static_cast<float>(z1->value), dimension, outline, fill});
}

void GlobalDataController::publish(std::shared_ptr<GlobalNBTLoadResult> result) {
    clearSections();
    appendLevelDatSection();

    const auto make_policy = [](QString title, QString short_label, QString icon) {
        GlobalNbtPolicy policy;
        policy.title = std::move(title);
        policy.shortLabel = std::move(short_label);
        policy.iconName = std::move(icon);
        return policy;
    };

    auto players = make_policy(QStringLiteral("Players"), QStringLiteral("P"), QStringLiteral("players"));
    players.presenter = rootKeyPresenter(QStringLiteral("qrc:/bedrockmap/icons/village/players.png"));
    players.keyResolver = playerKeyResolver();
    appendGeneralSection(std::move(players), result->playerData.data());

    appendVillageSection(*result);

    auto portals = make_policy(QStringLiteral("Portals"), QStringLiteral("⇄"), QStringLiteral("portal"));
    portals.singleRecord = true;
    portals.fixedKey = QStringLiteral("portals");
    appendGeneralSection(std::move(portals), result->portalData.data());

    addSection(std::make_unique<GlobalStructureSection>(std::move(result->structuresData), context_, this));

    auto maps = make_policy(QStringLiteral("Maps"), QStringLiteral("M"), QStringLiteral("map_item"));
    maps.mapPreview = true;
    maps.presenter = rootKeyPresenter(QStringLiteral("map_item"));
    maps.keyResolver = mapKeyResolver();
    appendGeneralSection(std::move(maps), result->mapData.data());

    auto other = make_policy(QStringLiteral("Other"), QStringLiteral("…"), QString());
    other.presenter = rootKeyPresenter({});
    other.keyResolver = otherKeyResolver();
    appendGeneralSection(std::move(other), result->otherData.data(), true);

    emit sectionsChanged();
    emit dirtyChanged();
    level_dat_root_.reset();
}

bool GlobalDataController::isDirty() const {
    return std::any_of(sections_storage_.begin(), sections_storage_.end(),
                       [](const auto& section) { return section && section->isDirty(); });
}

std::unordered_map<std::string, std::string> GlobalDataController::collectLevelDbChanges(QString* error) {
    std::unordered_map<std::string, std::string> result;
    if (error) error->clear();
    for (const auto& section : sections_storage_) {
        if (!section || section.get() == level_dat_section_) continue;
        std::unordered_map<std::string, std::string> section_changes;
        QString section_error;
        if (!section->collectLevelDbChanges(section_changes, section_error)) {
            if (error) {
                *error = QCoreApplication::translate("GlobalDataController", "%1: %2").arg(section->title(), section_error);
            }
            return {};
        }
        for (const auto& [key, value] : section_changes) result[key] = value;
    }
    return result;
}

std::unique_ptr<bl::nbt::compound_tag> GlobalDataController::levelDatSnapshot() const {
    return level_dat_section_ && level_dat_section_->isDirty() ? level_dat_section_->document()->itemCopy(0) : nullptr;
}

void GlobalDataController::markSaved() {
    for (const auto& section : sections_storage_) {
        if (section) section->markPersisted();
    }
    emit dirtyChanged();
}

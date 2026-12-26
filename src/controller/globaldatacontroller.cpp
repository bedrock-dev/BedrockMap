#include "controller/globaldatacontroller.h"

#include <qurl.h>

#include <QCoreApplication>
#include <QtConcurrent>
#include <algorithm>
#include <tuple>
#include <utility>

#include "base/appcontext.h"
#include "base/resourcemanager.h"
#include "controller/globalstructuresection.h"
#include "controller/nbtdocumentcontroller.h"
#include "global.h"
#include "loader/asynclevelloader.h"
#include "loader/globaldataservice.h"

namespace {

    NbtItemPresenter rootKeyPresenter(QString icon) {
        return [icon = std::move(icon)](const bl::nbt::compound_tag*, int, const QString& raw_key) {
            return NbtItemPresentation{raw_key, icon};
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
        error_ = result_->error;
        if (error_.isEmpty()) publish(result_);
        result_.reset();
        loading_ = false;
        loaded_ = error_.isEmpty();
        if (!loaded_) emit errorChanged();
        emit loadingChanged();
        emit loadedChanged();
    });
}

GlobalDataController::~GlobalDataController() { stopAndWait(); }

void GlobalDataController::clearSections() {
    sections_storage_.clear();
    level_dat_section_ = nullptr;
    sections_.clear();
    portal_section_ = -1;
    portal_sprites_.clear();
    player_section_ = -1;
    player_sprites_.clear();
    village_section_ = -1;
    village_rects_.clear();
    emit sectionsChanged();
    emit dirtyChanged();
}

void GlobalDataController::start(AsyncLevelLoader* loader) {
    if (!loader || loading_) return;
    stopAndWait();
    stop_.store(false, std::memory_order_release);
    clearSections();
    level_dat_root_ = loader->levelDatSnapshot();
    result_ = std::make_shared<GlobalNBTLoadResult>();
    loading_ = true;
    loaded_ = false;
    error_.clear();
    emit loadingChanged();
    emit loadedChanged();
    emit errorChanged();
    watcher_.setFuture(QtConcurrent::run([loader, result = result_, stop = &stop_] { loader->loadGlobalData(*result, *stop); }));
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
            appendVillageRect(*record.tag, record.dimension, raw_keys.back());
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
    village_section_ = static_cast<int>(sections_storage_.size());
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

void GlobalDataController::refreshPortals() {
    portal_sprites_.clear();
    if (portal_section_ < 0) return;
    auto* section = static_cast<GlobalNbtSection*>(sections_storage_[portal_section_].get());
    auto* root = section->document()->treeModel()->root();
    auto* records = root ? dynamic_cast<bl::nbt::list_tag*>(root->get_by_path("data.PortalRecords")) : nullptr;
    if (records) {
        const auto* icon = context_.resources().actorImage(QStringLiteral("portal"));
        for (size_t i = 0; i < records->value.size(); ++i) {
            const auto* entry = dynamic_cast<const bl::nbt::compound_tag*>(records->value[i]);
            if (!entry) continue;
            const auto read = [entry](const char* key) { return dynamic_cast<const bl::nbt::int_tag*>(entry->get(key)); };
            const auto* dim = read("DimId");
            const auto* x = read("TpX");
            const auto* y = read("TpY");
            const auto* z = read("TpZ");
            if (!dim || !x || !y || !z) continue;
            const auto key = QStringLiteral("%1:%2:%3:%4:%5").arg(i).arg(dim->value).arg(x->value).arg(y->value).arg(z->value);
            portal_sprites_.append(ActorSprite{icon,
                                               x->value + 0.5f,
                                               z->value + 0.5f,
                                               1.0f,
                                               QStringLiteral("portal"),
                                               0,
                                               {},
                                               float(y->value),
                                               dim->value,
                                               key,
                                               ActorSprite::Kind::Portal});
        }
    }
    emit portalSpritesChanged();
}

int GlobalDataController::locatePortal(const QString& key) {
    if (portal_section_ < 0) return -1;
    for (const auto& sprite : portal_sprites_) {
        if (sprite.recordKey != key) continue;
        auto* section = static_cast<GlobalNbtSection*>(sections_storage_[portal_section_].get());
        const auto path = QStringLiteral("data.PortalRecords[%1]").arg(key.section(':', 0, 0));
        return section->document()->treeModel()->revealPath(path) ? portal_section_ : -1;
    }
    return -1;
}

int GlobalDataController::locateRecord(int index, const QString& key) {
    if (index < 0 || key.isEmpty()) return -1;
    auto* section = static_cast<GlobalNbtSection*>(sections_storage_[index].get());
    const bool found = section->document()->locateRecord([&](const auto& record) { return record.raw_key == key; });
    return found ? index : -1;
}

void GlobalDataController::appendVillageRect(const bl::nbt::compound_tag& info, int dimension, const QString& key) {
    const auto* x0 = info.get("X0") ? info.get("X0")->as<const bl::nbt::int_tag*>() : nullptr;
    const auto* z0 = info.get("Z0") ? info.get("Z0")->as<const bl::nbt::int_tag*>() : nullptr;
    const auto* x1 = info.get("X1") ? info.get("X1")->as<const bl::nbt::int_tag*>() : nullptr;
    const auto* z1 = info.get("Z1") ? info.get("Z1")->as<const bl::nbt::int_tag*>() : nullptr;
    if (!x0 || !z0 || !x1 || !z1) return;

    const QColor outline(0, 223, 162, 255);
    QColor fill = outline;
    fill.setAlpha(30);
    village_rects_.push_back(OverlayRect{static_cast<float>(x0->value), static_cast<float>(z0->value), static_cast<float>(x1->value),
                                         static_cast<float>(z1->value), dimension, outline, fill, key});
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
    players.presenter = rootKeyPresenter(QStringLiteral("qrc:/bedrockmap/icons/others/player.png"));
    players.keyResolver = GlobalDataService::playerKeyResolver();
    player_section_ = static_cast<int>(sections_storage_.size());
    appendGeneralSection(std::move(players), result->playerData.data());
    const auto* icon = context_.resources().actorImage(QStringLiteral("player"));
    for (const auto& marker : result->playerMarkers) {
        player_sprites_.append(ActorSprite{icon,
                                           marker.x,
                                           marker.z,
                                           1.0f,
                                           QStringLiteral("player"),
                                           marker.uid,
                                           {},
                                           marker.y,
                                           marker.dimension,
                                           marker.key,
                                           ActorSprite::Kind::Player});
    }

    appendVillageSection(*result);

    auto portals = make_policy(QStringLiteral("Portals"), QStringLiteral("⇄"), QStringLiteral("portal"));
    portals.singleRecord = true;
    portals.fixedKey = QStringLiteral("portals");
    portal_section_ = static_cast<int>(sections_storage_.size());
    auto* portalSection = appendGeneralSection(std::move(portals), result->portalData.data());
    auto* tree = portalSection->document()->treeModel();
    connect(tree, &NbtTreeModel::documentChanged, this, &GlobalDataController::refreshPortals);
    connect(tree, &NbtTreeModel::modelReset, this, &GlobalDataController::refreshPortals);
    refreshPortals();

    addSection(std::make_unique<GlobalStructureSection>(std::move(result->structuresData), context_, this));

    auto maps = make_policy(QStringLiteral("Maps"), QStringLiteral("M"), QStringLiteral("map_item"));
    maps.mapPreview = true;
    maps.presenter = rootKeyPresenter(QStringLiteral("map_item"));
    maps.keyResolver = GlobalDataService::mapKeyResolver();
    appendGeneralSection(std::move(maps), result->mapData.data());

    auto other = make_policy(QStringLiteral("Other"), QStringLiteral("…"), QString());
    other.presenter = rootKeyPresenter({});
    other.keyResolver = GlobalDataService::otherKeyResolver();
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

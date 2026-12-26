#ifndef BEDROCKMAP_GLOBALDATACONTROLLER_H
#define BEDROCKMAP_GLOBALDATACONTROLLER_H

#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "controller/globaldatasection.h"
#include "controller/mapitemcontroller.h"
#include "controller/nbtdocumentcontroller.h"
#include "nbt.h"
#include "render/overlay.h"

class AsyncLevelLoader;
class AppContext;
struct GlobalNBTLoadResult;

struct GlobalNbtPolicy {
    QString title;
    QString shortLabel;
    QString iconName;
    bool readOnly{false};
    bool singleRecord{false};
    /// Whether navigation shows this section's record count.
    bool showCount{true};
    bool mapPreview{false};
    QString fixedKey;
    NbtItemPresenter presenter;
    NbtKeyResolver keyResolver;
    NbtImportedRootInitializer importedRootInitializer;
};

/// One expandable category in the right-hand global-data inspector. Its root is
/// a compound whose children are the original global records, so the standard
/// NbtTreeView can display and edit the stack without a second view type.
class GlobalNbtSection final : public GlobalDataSection {
    Q_OBJECT
    Q_PROPERTY(NbtDocumentController* document READ document CONSTANT)
    Q_PROPERTY(MapItemController* mapPreview READ mapPreview CONSTANT)

   public:
    GlobalNbtSection(GlobalNbtPolicy policy, std::vector<std::unique_ptr<bl::nbt::compound_tag>> roots, const QStringList& raw_keys,
                     AppContext& context, QObject* parent = nullptr);

    [[nodiscard]] int count() const override { return document_ ? document_->rootCount() : 0; }
    [[nodiscard]] NbtDocumentController* document() const { return document_; }
    [[nodiscard]] MapItemController* mapPreview() const { return map_preview_.get(); }
    [[nodiscard]] bool isDirty() const override { return document_ && document_->dirty(); }
    [[nodiscard]] bool isReadOnly() const override { return document_ && document_->readOnly(); }
    bool collectLevelDbChanges(std::unordered_map<std::string, std::string>& changes, QString& error) override {
        if (!document_) {
            error.clear();
            return true;
        }
        pending_plan_ = document_->prepareLevelDbChanges();
        if (!pending_plan_.error.isEmpty()) {
            error = pending_plan_.error;
            pending_plan_ = {};
            return false;
        }
        for (const auto& [key, value] : pending_plan_.changes) changes[key] = value;
        error.clear();
        return true;
    }
    void markPersisted() override {
        if (document_) document_->markPersisted(pending_plan_);
        pending_plan_ = {};
    }

   private:
    void enableMapPreview();
    void reloadMapPreview();

    NbtDocumentController* document_{nullptr};
    AppContext& context_;
    std::unique_ptr<MapItemController> map_preview_;
    NbtLevelDbPlan pending_plan_;
};

/// Loads the world's global NBT records once per session and publishes them as
/// independent section models. Saving and specialized editors are intentionally
/// outside this controller for now.
class GlobalDataController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList sections READ sections NOTIFY sectionsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool dirty READ isDirty NOTIFY dirtyChanged)

   public:
    explicit GlobalDataController(AppContext& context, QObject* parent = nullptr);
    ~GlobalDataController() override;

    Q_INVOKABLE int locateVillage(const QString& key) { return locateRecord(village_section_, key); }
    Q_INVOKABLE int locatePortal(const QString& key);
    [[nodiscard]] const QVector<ActorSprite>& portalSprites() const { return portal_sprites_; }
    Q_INVOKABLE int locatePlayer(const QString& key) { return locateRecord(player_section_, key); }
    [[nodiscard]] const QVector<ActorSprite>& playerSprites() const { return player_sprites_; }
    [[nodiscard]] QVariantList sections() const { return sections_; }
    [[nodiscard]] bool loading() const { return loading_; }
    [[nodiscard]] bool loaded() const { return loaded_; }
    [[nodiscard]] QString error() const { return error_; }
    [[nodiscard]] const std::vector<OverlayRect>& villageRects() const { return village_rects_; }
    [[nodiscard]] bool isDirty() const;
    [[nodiscard]] std::unordered_map<std::string, std::string> collectLevelDbChanges(QString* error = nullptr);
    [[nodiscard]] std::unique_ptr<bl::nbt::compound_tag> levelDatSnapshot() const;
    void markSaved();

    void start(AsyncLevelLoader* loader);
    QFuture<void> requestStop();
    void stopAndWait();

   signals:
    void portalSpritesChanged();
    void sectionsChanged();
    void loadingChanged();
    void loadedChanged();
    void errorChanged();
    void dirtyChanged();

   private:
    void clearSections();
    void publish(std::shared_ptr<GlobalNBTLoadResult> result);
    GlobalNbtSection* appendGeneralSection(GlobalNbtPolicy policy, const std::unordered_map<std::string, bl::nbt::compound_tag*>& data,
                                           bool skip_portals = false);
    template <class Section>
    Section* addSection(std::unique_ptr<Section> section) {
        auto* section_ptr = section.get();
        registerSection(std::move(section));
        return section_ptr;
    }
    void registerSection(std::unique_ptr<GlobalDataSection> section);
    void appendVillageSection(const GlobalNBTLoadResult& result);
    void appendVillageRect(const bl::nbt::compound_tag& info, int dimension, const QString& key);
    void appendLevelDatSection();

    QFutureWatcher<void> watcher_;
    std::shared_ptr<GlobalNBTLoadResult> result_;
    std::unique_ptr<bl::nbt::compound_tag> level_dat_root_;
    std::vector<std::unique_ptr<GlobalDataSection>> sections_storage_;
    GlobalNbtSection* level_dat_section_{nullptr};
    AppContext& context_;
    QVariantList sections_;
    std::atomic_bool stop_{false};
    bool loading_{false};
    bool loaded_{false};
    QString error_;
    int locateRecord(int index, const QString& key);
    void refreshPortals();
    QVector<ActorSprite> portal_sprites_;
    int portal_section_{-1};
    QVector<ActorSprite> player_sprites_;
    int player_section_{-1};
    int village_section_{-1};
    std::vector<OverlayRect> village_rects_;
};

#endif  // BEDROCKMAP_GLOBALDATACONTROLLER_H

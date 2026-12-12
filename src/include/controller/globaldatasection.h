#ifndef BEDROCKMAP_GLOBALDATASECTION_H
#define BEDROCKMAP_GLOBALDATASECTION_H

#include <QObject>
#include <QString>
#include <string>
#include <unordered_map>
#include <utility>

/// Navigation metadata of one global-data section.
struct GlobalDataSectionInfo {
    QString title;
    QString shortLabel;
    QString iconName;
    /// Whether navigation shows this section's record count.
    bool showCount{true};
};

/// Common navigation and save lifecycle of the global-data sections. Content
/// properties are declared by each subclass and read only by the page that
/// matches its kind.
class GlobalDataSection : public QObject {
    Q_OBJECT
    Q_PROPERTY(Kind kind READ kind CONSTANT)
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QString shortLabel READ shortLabel CONSTANT)
    Q_PROPERTY(QString iconName READ iconName CONSTANT)
    Q_PROPERTY(bool showCount READ showCount CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool dirty READ isDirty NOTIFY dirtyChanged)
    Q_PROPERTY(bool readOnly READ isReadOnly CONSTANT)

   public:
    enum Kind {
        NbtKind,
        StructureKind,
    };
    Q_ENUM(Kind)

    GlobalDataSection(Kind kind, GlobalDataSectionInfo info, QObject* parent = nullptr)
        : QObject(parent), kind_(kind), info_(std::move(info)) {}

    [[nodiscard]] Kind kind() const { return kind_; }
    [[nodiscard]] QString title() const { return info_.title; }
    [[nodiscard]] QString shortLabel() const { return info_.shortLabel; }
    [[nodiscard]] QString iconName() const { return info_.iconName; }
    [[nodiscard]] bool showCount() const { return info_.showCount; }

    [[nodiscard]] virtual int count() const = 0;
    [[nodiscard]] virtual bool isDirty() const = 0;
    [[nodiscard]] virtual bool isReadOnly() const { return false; }
    virtual bool collectLevelDbChanges(std::unordered_map<std::string, std::string>& changes, QString& error) = 0;
    virtual void markPersisted() = 0;

   signals:
    void countChanged();
    void dirtyChanged();

   private:
    Kind kind_;
    GlobalDataSectionInfo info_;
};

#endif  // BEDROCKMAP_GLOBALDATASECTION_H

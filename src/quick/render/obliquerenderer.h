#pragma once
#include "render/oblique.h"
#include "terrainframe.h"
class QQuickWindow;
class QSGNode;

class ObliqueRenderer {
   public:
    QSGNode* render(QSGNode* oldNode, const TerrainFrameState& frame, bool& repaint, QColor grid, const QRect& selection,
                    QColor selectionColor);
    [[nodiscard]] std::optional<oblique::Hit> pick(QPointF point) const;
    [[nodiscard]] QVariantList labels() const;

   private:
    // Snapshot written during scene graph sync, read by GUI input handlers.
    struct Tile {
        QPoint region;
        QPointF origin;
        QImage surface;
        QList<QPoint> corners;
    };
    QList<Tile> tiles_;
    QSizeF viewport_;
    double scale_{};
};

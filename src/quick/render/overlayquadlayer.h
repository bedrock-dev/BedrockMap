#ifndef BEDROCKMAP_OVERLAYQUADLAYER_H
#define BEDROCKMAP_OVERLAYQUADLAYER_H

#include <QColor>
#include <QRectF>
#include <QVector>
#include <vector>

class QSGGeometryNode;
class QSGNode;

struct OverlayQuad {
    /// Rectangle in overlay item pixels.
    QRectF rect;
    QColor fill;
    QColor outline;
    qreal outlineWidth{0.0};
};

/// Owns reusable colored-quad scene-graph batches. The layer is render-thread
/// state; callers publish immutable snapshots from the GUI thread separately.
class OverlayQuadLayer final {
   public:
    void update(QSGNode* root, const QVector<OverlayQuad>& quads, QSGNode* before = nullptr, bool prepend = false);
    void resetSceneGraph();
    [[nodiscard]] QSGNode* node() const;

   private:
    struct NodeSlot {
        QSGGeometryNode* node{nullptr};
        int capacity{0};
    };
    /// Consecutive sibling nodes; large batches are split so no single
    /// geometry exceeds the scene graph's 16-bit index range.
    std::vector<NodeSlot> nodes_;
};

#endif  // BEDROCKMAP_OVERLAYQUADLAYER_H

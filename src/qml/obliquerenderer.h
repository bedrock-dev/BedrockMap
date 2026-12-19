#pragma once
#include "terrainframe.h"
class QQuickWindow;
class QSGNode;

class ObliqueRenderer {
   public:
    static QSGNode* render(QSGNode* oldNode, const TerrainFrameState& frame, bool& repaint);
};

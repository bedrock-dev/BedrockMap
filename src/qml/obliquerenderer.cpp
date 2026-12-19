#include "obliquerenderer.h"

#include <QQuickWindow>
#include <QSGGeometry>
#include <QSGMaterialShader>
#include <QSGNode>
#include <cstring>

#include "render/oblique.h"
#include "terrainmaterial.h"

namespace {
    struct ObliqueMaterial final : QSGMaterial {
        explicit ObliqueMaterial(QSGTexture* texture) : colors(texture) {
            setFlag(Blending);
            colors->setFiltering(QSGTexture::Nearest);
        }
        QSGMaterialType* type() const override {
            static QSGMaterialType type;
            return &type;
        }
        QSGMaterialShader* createShader(QSGRendererInterface::RenderMode) const override;
        std::unique_ptr<QSGTexture> colors;
    };

    struct ObliqueShader final : QSGMaterialShader {
        ObliqueShader() {
            setShaderFileName(VertexStage, QStringLiteral(":/bedrockmap/shaders/terrainarray.vert.qsb"));
            setShaderFileName(FragmentStage, QStringLiteral(":/bedrockmap/shaders/oblique.frag.qsb"));
        }
        bool updateUniformData(RenderState& state, QSGMaterial* material, QSGMaterial*) override {
            const QSize size = static_cast<ObliqueMaterial*>(material)->colors->textureSize();
            const float view[] = {float(size.width()), float(size.height()), state.opacity(), 0.f};
            auto* data = state.uniformData()->data();
            std::memcpy(data, state.combinedMatrix().constData(), 16 * sizeof(float));
            std::memcpy(data + 16 * sizeof(float), view, sizeof(view));
            return true;
        }
        void updateSampledImage(RenderState& state, int, QSGTexture** texture, QSGMaterial* material, QSGMaterial*) override {
            *texture = static_cast<ObliqueMaterial*>(material)->colors.get();
            (*texture)->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
        }
    };

    QSGMaterialShader* ObliqueMaterial::createShader(QSGRendererInterface::RenderMode) const { return new ObliqueShader; }

    struct ObliqueTileNode final : QSGGeometryNode {
        explicit ObliqueTileNode(QSGTexture* texture) : paint(texture) {
            setGeometry(&quad);
            setMaterial(&paint);
        }
        QSGGeometry quad{QSGGeometry::defaultAttributes_TexturedPoint2D(), 4};
        ObliqueMaterial paint;
        QPoint region;
        QPoint offset;
        int depth() const { return region.x() + region.y(); }
    };

}  // namespace

QSGNode* ObliqueRenderer::render(QSGNode* oldNode, const TerrainFrameState& frame, bool& repaint) {
    const auto& camera = frame.camera;
    const auto windowRegions = frame.request.regions;
    bool reset = false;
    QRegion stale;
    auto& ready = frame.delivery;
    ready.beginSync(camera.dimension, stale, reset);
    auto* root = oldNode ? oldNode : new QSGNode;
    for (auto* child = root->firstChild(); child;) {
        auto* tile = static_cast<ObliqueTileNode*>(child);
        child = child->nextSibling();
        if (reset || !windowRegions.contains(tile->region) ||
            stale.intersects(QRect(tile->region * constant::RW, QSize(constant::RW, constant::RW)))) {
            root->removeChildNode(tile);
            delete tile;
        }
    }
    // Neighbouring projected regions overlap. Along a ray both coordinates
    // increase towards the viewer, so a stable back-to-front order suffices.
    qint64 bytes = 0;
    while (!ready.empty() && bytes < 4 * 1024 * 1024) {
        auto delivery = ready.pop();
        const QPoint pos(delivery.key.x, delivery.key.z);
        if (delivery.key.layer != frame.request.layer || delivery.key.dimension != camera.dimension || !windowRegions.contains(pos))
            continue;
        QSGNode* before = nullptr;
        for (auto* child = root->firstChild(); child; child = child->nextSibling()) {
            auto* tile = static_cast<ObliqueTileNode*>(child);
            if (tile->region == pos) {
                before = tile->nextSibling();
                root->removeChildNode(tile);
                delete tile;
                break;
            }
            if (tile->depth() > pos.x() + pos.y()) {
                before = tile;
                break;
            }
        }
        if (delivery.empty || delivery.color.isNull()) continue;
        auto* texture = frame.window->createTextureFromImage(delivery.color);
        if (!texture) continue;
        auto* tile = new ObliqueTileNode(texture);
        tile->region = pos;
        tile->offset = delivery.color.offset();
        if (before)
            root->insertChildNodeBefore(tile, before);
        else
            root->appendChildNode(tile);
        bytes += delivery.color.sizeInBytes();
    }
    if (!ready.empty()) repaint = true;
    const QPointF center(frame.size.width() * 0.5, frame.size.height() * 0.5);
    const qreal scale = camera.pixelsPerChunk * oblique::pixelScale / 16.0;
    for (auto* child = root->firstChild(); child; child = child->nextSibling()) {
        auto* tile = static_cast<ObliqueTileNode*>(child);
        const QPointF delta = QPointF(tile->region) * terrain_render_config::region_blocks - camera.center * 16;
        const QPointF origin = center + (oblique::project(delta) + tile->offset) * scale;
        const QRectF rect(origin, QSizeF(tile->paint.colors->textureSize()) * scale);
        QSGGeometry::updateTexturedRectGeometry(&tile->quad, rect, QRectF(0, 0, 1, 1));
        tile->markDirty(QSGNode::DirtyGeometry);
    }
    return root;
}

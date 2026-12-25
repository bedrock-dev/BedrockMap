#include "obliquerenderer.h"

#include <QQuickWindow>
#include <QSGGeometry>
#include <QSGMaterialShader>
#include <QSGNode>
#include <cmath>
#include <cstring>

#include "render/oblique.h"
#include "terrainmaterial.h"

namespace {
    struct ObliqueMaterial final : QSGMaterial {
        ObliqueMaterial(QSGTexture* texture, QSGTexture* faces) : colors(texture), surfaces(faces) {
            surfaces->setFiltering(QSGTexture::Nearest);
            setFlag(Blending);
            colors->setFiltering(QSGTexture::Nearest);
        }
        QSGMaterialType* type() const override {
            static QSGMaterialType type;
            return &type;
        }
        QSGMaterialShader* createShader(QSGRendererInterface::RenderMode) const override;
        std::unique_ptr<QSGTexture> colors, surfaces;
        QColor grid;
        QColor selectionColor;
        QRect selection;
        bool coarse{};
        float base{};
    };

    struct ObliqueShader final : QSGMaterialShader {
        ObliqueShader() {
            setShaderFileName(VertexStage, obliqueGridVertexShader());
            setShaderFileName(FragmentStage, obliqueGridFragmentShader());
        }
        bool updateUniformData(RenderState& state, QSGMaterial* material, QSGMaterial*) override {
            const auto* paint = static_cast<ObliqueMaterial*>(material);
            const QSize size = paint->colors->textureSize();
            const QColor grid = paint->grid;
            // The alpha sign selects sparse four-chunk spacing without changing opacity.
            const float params[] = {grid.redF(), grid.greenF(), grid.blueF(), paint->coarse ? -grid.alphaF() : grid.alphaF()};
            const float view[] = {float(size.width()), float(size.height()), state.opacity(), paint->base};
            auto* data = state.uniformData()->data();
            std::memcpy(data, state.combinedMatrix().constData(), 16 * sizeof(float));
            std::memcpy(data + 16 * sizeof(float), view, sizeof(view));
            std::memcpy(data + 20 * sizeof(float), params, sizeof(params));
            const auto fill = paint->selectionColor;
            const QRect rect = paint->selection;
            const float selection[] = {fill.redF(), fill.greenF(), fill.blueF(), rect.isEmpty() ? -1.f : fill.alphaF()};
            std::memcpy(data + 24 * sizeof(float), selection, sizeof(selection));
            // Tile-local block bounds with an exclusive maximum, including across tile seams.
            const float bounds[] = {rect.left() * 16.f, rect.top() * 16.f, (rect.right() + 1) * 16.f, (rect.bottom() + 1) * 16.f};
            std::memcpy(data + 28 * sizeof(float), bounds, sizeof(bounds));
            return true;
        }
        void updateSampledImage(RenderState& state, int binding, QSGTexture** texture, QSGMaterial* material, QSGMaterial*) override {
            auto* paint = static_cast<ObliqueMaterial*>(material);
            *texture = binding == 1 ? paint->colors.get() : paint->surfaces.get();
            (*texture)->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
        }
    };

    QSGMaterialShader* ObliqueMaterial::createShader(QSGRendererInterface::RenderMode) const { return new ObliqueShader; }

    struct ObliqueTileNode final : QSGGeometryNode {
        ObliqueTileNode(QSGTexture* texture, QSGTexture* faces, const QImage& image) : paint(texture, faces), surface(image) {
            paint.base = float(surface.offset().y() / 2 - oblique::maxY);
            // Chunk corners project onto just 15 vertical lines in a 128-block region.
            constexpr int side = terrain_render_config::region_blocks;
            for (int d = 16 - side; d < side; d += 16) {
                for (int row = 0; row < surface.height(); row += 2) {
                    const QPoint corner(2 * (side + d), row);
                    const auto hit = oblique::pick(surface, corner + QPointF(.5, .5));
                    if (hit && hit->face == oblique::Face::Top && hit->x % 16 == 0 && hit->z % 16 == 0) corners.append(corner);
                }
            }
            setGeometry(&quad);
            setMaterial(&paint);
        }
        QSGGeometry quad{QSGGeometry::defaultAttributes_TexturedPoint2D(), 4};
        ObliqueMaterial paint;
        QImage surface;
        QList<QPoint> corners;
        QPoint region;
        QPoint offset;
        int depth() const { return region.x() + region.y(); }
    };

}  // namespace

QSGNode* ObliqueRenderer::render(QSGNode* oldNode, const TerrainFrameState& frame, bool& repaint, QColor grid, const QRect& selection,
                                 QColor selectionColor) {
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
        if (delivery.surface.isNull()) continue;
        std::unique_ptr<QSGTexture> texture(frame.window->createTextureFromImage(delivery.color));
        std::unique_ptr<QSGTexture> faces(frame.window->createTextureFromImage(delivery.surface));
        if (!texture || !faces) continue;
        auto* tile = new ObliqueTileNode(texture.release(), faces.release(), delivery.surface);
        tile->region = pos;
        tile->offset = delivery.color.offset();
        if (before)
            root->insertChildNodeBefore(tile, before);
        else
            root->appendChildNode(tile);
        bytes += delivery.color.sizeInBytes() + delivery.surface.sizeInBytes();
    }
    if (!ready.empty()) repaint = true;
    tiles_.clear();
    viewport_ = frame.size;
    const QPointF center(frame.size.width() * 0.5, frame.size.height() * 0.5);
    const auto plane = oblique::planeTransform(camera.center, center, camera.pixelsPerChunk);
    scale_ = camera.pixelsPerChunk * oblique::pixelScale / 16.0;
    for (auto* child = root->firstChild(); child; child = child->nextSibling()) {
        auto* tile = static_cast<ObliqueTileNode*>(child);
        const QPointF chunk = QPointF(tile->region) * (terrain_render_config::region_blocks / 16.0);
        const QPointF origin = plane.map(chunk) + QPointF(tile->offset) * scale_;
        const QRectF rect(origin, QSizeF(tile->paint.colors->textureSize()) * scale_);
        if (rect.intersects(QRectF({}, viewport_))) tiles_.append({tile->region, origin, tile->surface, tile->corners});
        tile->paint.grid = grid;
        const QPoint base = tile->region * constant::RW;
        tile->paint.selectionColor = selectionColor;
        tile->paint.selection =
            selection.intersects(QRect(base, QSize(constant::RW, constant::RW))) ? selection.translated(-base) : QRect{};
        tile->paint.coarse = camera.pixelsPerChunk < 32;
        QSGGeometry::updateTexturedRectGeometry(&tile->quad, rect, QRectF(0, 0, 1, 1));
        tile->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    }
    return root;
}

std::optional<oblique::Hit> ObliqueRenderer::pick(QPointF point) const {
    // Frontmost nonempty triangle wins, reversing the actual paint order.
    for (auto it = tiles_.crbegin(); it != tiles_.crend(); ++it) {
        auto hit = oblique::pick(it->surface, (point - it->origin) / scale_);
        if (!hit) continue;
        const QPoint base = it->region * terrain_render_config::region_blocks;
        hit->x += base.x();
        hit->z += base.y();
        return hit;
    }
    return {};
}

QVariantList ObliqueRenderer::labels() const {
    QVariantList result;
    if (tiles_.empty() || scale_ <= 0) return result;
    int step = 16;
    while (step * scale_ < 56) step *= 2;
    const QRectF bounds = QRectF({}, viewport_).adjusted(-145, -24, 0, 0);
    QList<QRectF> occupied;
    for (const auto& tile : tiles_) {
        for (const auto& corner : tile.corners) {
            const QPointF point = tile.origin + QPointF(corner) * scale_;
            if (!bounds.contains(point)) continue;
            const auto local = oblique::pick(tile.surface, corner + QPointF(.5, .5));
            if (!local) continue;
            const QPoint block = tile.region * terrain_render_config::region_blocks + QPoint(local->x, local->z);
            if (block.x() % step || block.y() % step) continue;
            const auto front = pick(point + QPointF(.5, .5) * scale_);
            if (!front || front->x != block.x() || front->z != block.y() || front->y != local->y) continue;
            const QRectF label(point, QSizeF(135, 22));
            if (std::any_of(occupied.begin(), occupied.end(), [&](const QRectF& other) { return other.intersects(label); })) continue;
            occupied.append(label);
            result.append(
                QVariantMap{{"px", point.x() + 2}, {"py", point.y() + 2}, {"text", QStringLiteral("%1,%2").arg(block.x()).arg(block.y())}});
        }
    }
    return result;
}

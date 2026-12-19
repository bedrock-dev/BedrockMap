#include "overlayquadlayer.h"

#include <QColor>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGNode>
#include <QSGVertexColorMaterial>
#include <algorithm>

namespace {
    // The scene graph renders merged batches with 16-bit indices, so a single
    // geometry node must stay below 65536 vertices or the excess is dropped.
    // Keep each node a whole number of 6-vertex quads under that limit.
    constexpr int max_vertices_per_node = (65535 / 6) * 6;

    int quadVertexCount(const OverlayQuad& quad) {
        if (quad.rect.isEmpty()) return 0;
        int count = quad.fill.isValid() && quad.fill.alpha() > 0 ? 6 : 0;
        if (quad.outline.isValid() && quad.outline.alpha() > 0 && quad.outlineWidth > 0.0) count += 24;
        return count;
    }

    QSGGeometryNode* createNode() {
        auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        geometry->setVertexDataPattern(QSGGeometry::DynamicPattern);
        auto* node = new QSGGeometryNode;
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry, true);
        auto* material = new QSGVertexColorMaterial;
        material->setFlag(QSGMaterial::Blending, true);
        node->setMaterial(material);
        node->setFlag(QSGNode::OwnsMaterial, true);
        return node;
    }
}  // namespace

void OverlayQuadLayer::update(QSGNode* root, const QVector<OverlayQuad>& quads, QSGNode* before, bool prepend) {
    if (!root) return;

    int required_vertices = 0;
    for (const auto& quad : quads) required_vertices += quadVertexCount(quad);
    const int required_nodes = (required_vertices + max_vertices_per_node - 1) / max_vertices_per_node;

    // Release nodes that are no longer needed. Detached nodes would not be
    // freed with the scene graph, so delete them instead of parking them.
    while (static_cast<int>(nodes_.size()) > required_nodes) {
        QSGGeometryNode* node = nodes_.back().node;
        if (node->parent()) node->parent()->removeChildNode(node);
        delete node;
        nodes_.pop_back();
    }
    if (required_nodes == 0) return;

    while (static_cast<int>(nodes_.size()) < required_nodes) nodes_.push_back(NodeSlot{createNode(), 0});

    for (std::size_t i = 0; i < nodes_.size(); ++i) {
        QSGGeometryNode* node = nodes_[i].node;
        if (node->parent()) continue;
        if (i > 0 && nodes_[i - 1].node->parent() == root)
            root->insertChildNodeAfter(node, nodes_[i - 1].node);
        else if (prepend)
            root->prependChildNode(node);
        else if (before && before->parent() == root)
            root->insertChildNodeBefore(node, before);
        else
            root->appendChildNode(node);
    }

    // Size every node for its share of the vertices before writing.
    QVector<QSGGeometry::ColoredPoint2D*> buffers(required_nodes, nullptr);
    for (int i = 0; i < required_nodes; ++i) {
        const int share = std::min(max_vertices_per_node, required_vertices - i * max_vertices_per_node);
        auto& slot = nodes_[static_cast<std::size_t>(i)];
        if (slot.capacity < share) {
            auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), share);
            geometry->setDrawingMode(QSGGeometry::DrawTriangles);
            geometry->setVertexDataPattern(QSGGeometry::DynamicPattern);
            // QSGGeometryNode owns the previous geometry and releases it itself.
            slot.node->setGeometry(geometry);
            slot.capacity = share;
        }
        buffers[i] = slot.node->geometry()->vertexDataAsColoredPoint2D();
    }

    int node_index = 0;
    int vertex = 0;
    QVector<int> written(required_nodes, 0);
    const auto addQuad = [&](const QRectF& rect, const QColor& color) {
        if (rect.isEmpty() || !color.isValid() || color.alpha() == 0) return;
        if (vertex + 6 > max_vertices_per_node) {
            written[node_index] = vertex;
            ++node_index;
            vertex = 0;
        }
        auto* vertices = buffers[node_index];
        const auto alpha = static_cast<uchar>(color.alpha());
        const auto premultiply = [alpha](int channel) { return static_cast<uchar>((channel * alpha + 127) / 255); };
        const auto red = premultiply(color.red());
        const auto green = premultiply(color.green());
        const auto blue = premultiply(color.blue());
        const float left = static_cast<float>(rect.left());
        const float top = static_cast<float>(rect.top());
        const float right = static_cast<float>(rect.right());
        const float bottom = static_cast<float>(rect.bottom());
        vertices[vertex++].set(left, top, red, green, blue, alpha);
        vertices[vertex++].set(right, top, red, green, blue, alpha);
        vertices[vertex++].set(left, bottom, red, green, blue, alpha);
        vertices[vertex++].set(right, top, red, green, blue, alpha);
        vertices[vertex++].set(right, bottom, red, green, blue, alpha);
        vertices[vertex++].set(left, bottom, red, green, blue, alpha);
    };

    for (const auto& quad : quads) {
        const QRectF rect = quad.rect.normalized();
        if (rect.isEmpty()) continue;
        addQuad(rect, quad.fill);
        if (!quad.outline.isValid() || quad.outline.alpha() == 0 || quad.outlineWidth <= 0.0) continue;
        const qreal border = std::min(quad.outlineWidth, std::min(rect.width(), rect.height()) / 2.0);
        addQuad(QRectF(rect.left(), rect.top(), rect.width(), border), quad.outline);
        addQuad(QRectF(rect.left(), rect.bottom() - border, rect.width(), border), quad.outline);
        addQuad(QRectF(rect.left(), rect.top() + border, border, rect.height() - border * 2.0), quad.outline);
        addQuad(QRectF(rect.right() - border, rect.top() + border, border, rect.height() - border * 2.0), quad.outline);
    }
    written[node_index] = vertex;

    for (int i = 0; i < required_nodes; ++i) {
        QSGGeometryNode* node = nodes_[static_cast<std::size_t>(i)].node;
        node->geometry()->setVertexCount(written[i]);
        node->geometry()->markVertexDataDirty();
        node->markDirty(QSGNode::DirtyGeometry);
    }
}

void OverlayQuadLayer::resetSceneGraph() { nodes_.clear(); }

QSGNode* OverlayQuadLayer::node() const { return nodes_.empty() ? nullptr : nodes_.front().node; }

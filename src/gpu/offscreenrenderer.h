#pragma once
#include <rhi/qrhi.h>

#include <QCache>
#include <QCoreApplication>
#include <QFuture>
#include <QThreadPool>
#include <memory>

#include "gpu/terrainshader.h"
#include "render/mapexportrequest.h"

class QOffscreenSurface;
class AsyncLevelLoader;

class OffscreenRenderer {
    Q_DECLARE_TR_FUNCTIONS(OffscreenRenderer)
   public:
    OffscreenRenderer(AsyncLevelLoader& loader, const MapExportRequest& request, MapExportProgress& progress)
        : loader_(loader),
          request_(request),
          progress_(progress),
          settings_(request.style),
          lod_(request.lod()),
          texels_(TerrainTiles::texelsPerRegion(lod_)) {}

    bool initialize(QOffscreenSurface* surface, QSize targetLimit, bool sequential);
    [[nodiscard]] int blockHeight() const { return size_.height(); }
    QString renderInto(QPoint origin, QImage& image);
    void logTimings() const;
    QThreadPool& workers() { return workers_; }

   private:
    struct Slot {
        QPoint region;
        bool occupied = false;
        bool empty = false;
    };

    bool render(QPoint offset, QImage& strip);
    bool prepare(QRect regions, QPoint origin, QImage& page, QVector<QRhiTextureUploadEntry>& colors,
                 QVector<QRhiTextureUploadEntry>& surfaces);
    AsyncLevelLoader& loader_;
    const MapExportRequest& request_;
    MapExportProgress& progress_;
    TerrainRenderSettingsSnapshot settings_;
    const int lod_;
    const int texels_;
    int margin_{};
    int pitch_{};
    QSize size_;
    bool sequential_{};
    QPoint imageOrigin_;
    bool first_{true};
    QString failure_;
    QVector<Slot> slots_;
    std::unique_ptr<QRhi> rhi_;
    std::unique_ptr<QRhiTexture> output_, colors_, surfaces_, table_, overview_, palette_;
    std::unique_ptr<QRhiSampler> sampler_;
    std::unique_ptr<QRhiBuffer> vertices_, uniforms_;
    std::unique_ptr<QRhiRenderPassDescriptor> pass_;
    std::unique_ptr<QRhiTextureRenderTarget> target_;
    std::unique_ptr<QRhiShaderResourceBindings> bindings_;
    std::unique_ptr<QRhiGraphicsPipeline> pipeline_;
    void prefetch(QPoint offset);
    QVector<QPoint> regionsFor(QPoint offset) const;
    int slotIndex(QPoint p) const {
        const auto modulo = [this](int x) { return (x % pitch_ + pitch_) % pitch_; };
        return modulo(p.y()) * pitch_ + modulo(p.x());
    }
    bool outsideSelection(QPoint offset) const {
        if (request_.content.oblique() || request_.selection.isEmpty()) return false;
        const auto visible = request_.blockRect(QRect(offset, size_).intersected(QRect({}, request_.size)));
        return !request_.selection.intersects(QRectF(visible.topLeft() / 16, visible.size() / 16).toAlignedRect());
    }
    void schedule(QPoint pos);
    bool consume(const QVector<QPoint>& keys, const std::function<void(QPoint, const TerrainTileSnapshot&)>& use);
    bool renderOblique(QPoint offset, QImage& strip);
    bool draw(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch* updates, QPoint offset, QImage& strip);
    QSize nativeSize_;
    QCache<QPoint, TerrainTileSnapshot> cache_;
    QHash<QPoint, QFuture<TerrainTileSnapshot>> pending_;
    qint64 waitNs_ = 0, gpuNs_ = 0, hits_ = 0, skipped_ = 0, baked_ = 0;
    std::atomic<qint64> bakeNs_{0};
    // Destroy the pool first so workers finish before their captured state is released.
    QThreadPool workers_;
};

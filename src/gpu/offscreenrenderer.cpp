#include "offscreenrenderer.h"

#include <rhi/qrhi_platform.h>

#include <QFile>
#include <QOffscreenSurface>
#include <QPainter>
#include <QScopeGuard>
#include <QtConcurrent>
#include <bit>
#include <cmath>
#include <cstring>

#include "loader/asynclevelloader.h"
#include "loguru/loguru.hpp"
#include "render/oblique.h"

namespace {
    constexpr int regionBlocks = terrain_render_config::region_blocks;
    constexpr int levels = terrain_render_config::page_table_levels;
    constexpr int pageSide = 32;

    QShader shader(const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? QShader::fromSerialized(file.readAll()) : QShader{};
    }

    struct Uniforms {
        float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        TerrainArrayUniformBody body;
    };

}  // namespace
bool OffscreenRenderer::initialize(QOffscreenSurface* surface, QSize targetLimit, bool sequential) {
    sequential_ = sequential;
    // The export worker owns its device independently of Qt Quick's scene graph.
#if defined(Q_OS_WIN)
    Q_UNUSED(surface);
    QRhiD3D11InitParams params;
    rhi_.reset(QRhi::create(QRhi::D3D11, &params));
#elif QT_CONFIG(opengl)
    if (!surface) return false;
    QRhiGles2InitParams params;
    params.fallbackSurface = surface;
    params.format = surface->format();
    rhi_.reset(QRhi::create(QRhi::OpenGLES2, &params));
#else
    Q_UNUSED(surface);
    return false;
#endif
    if (!rhi_ || (!request_.content.oblique() && !rhi_->isFeatureSupported(QRhi::TextureArrays))) return false;
    const auto& gpu = settings_.gpu;
    margin_ = std::max({16, shadowReachBlocks(gpu), qCeil(gpu.ao_radius), qCeil(gpu.biome_blend_blocks)}) + 2 * lod_;
    const int limit = rhi_->resourceLimit(QRhi::TextureArraySizeMax);
    const int budget = std::clamp(request_.execution.tileCacheSizeMB, 1, 96);
    const int layers = std::min(limit, std::max(16, budget * 1024 * 1024 / (8 * texels_ * texels_)));
    const int maxPitch = std::min(pageSide, int(std::sqrt(layers)));
    // One array slice per region, including a guard band for shadow and AO samples.
    const int span = (maxPitch - 1) * regionBlocks - 2 * margin_;
    cache_.setMaxCost(budget * 1024 * 1024);
    const int limitSide = std::min(2048, rhi_->resourceLimit(QRhi::TextureSizeMax));
    const double scale = oblique::pixelScale * request_.output.pixelsPerChunk / 16;
    const int side =
        std::min(limitSide, request_.content.oblique() ? qFloor((limitSide - 16) * scale) : span * request_.output.pixelsPerChunk / 16);
    if (side <= 0) return false;
    size_ = targetLimit.boundedTo(QSize(side, side));
    const double blocks = std::max(size_.width(), size_.height()) * 16.0 / request_.output.pixelsPerChunk;
    pitch_ = qCeil((blocks + 2 * margin_) / regionBlocks) + 1;
    if (size_.isEmpty() || (!request_.content.oblique() && pitch_ > maxPitch)) return false;
    if (request_.content.oblique())
        nativeSize_ = QSize(qCeil(size_.width() / scale) + 12, qCeil(size_.height() / scale) + 8);
    else
        slots_.resize(pitch_ * pitch_);
    workers_.setMaxThreadCount(std::clamp(request_.execution.threadCount, 1, request_.content.oblique() ? 8 : 32));

    using T = QRhiTexture;
    output_.reset(rhi_->newTexture(T::RGBA8, size_, 1, T::RenderTarget | T::UsedAsTransferSource));
    if (request_.content.oblique())
        colors_.reset(rhi_->newTexture(T::RGBA8, nativeSize_));
    else {
        colors_.reset(rhi_->newTextureArray(T::RGBA8, slots_.size(), {texels_, texels_}));
        surfaces_.reset(rhi_->newTextureArray(T::RGBA8, slots_.size(), {texels_, texels_}));
        table_.reset(rhi_->newTextureArray(T::RGBA8, levels, {pageSide, pageSide}));
        overview_.reset(rhi_->newTexture(T::RGBA8, {1, 1}));
        palette_.reset(rhi_->newTexture(T::RGBA8, TerrainTiles::biomePaletteImage().size()));
    }
    for (auto* texture : {output_.get(), colors_.get(), surfaces_.get(), table_.get(), overview_.get(), palette_.get()})
        if (texture && !texture->create()) return false;
    sampler_.reset(rhi_->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None, QRhiSampler::ClampToEdge,
                                    QRhiSampler::ClampToEdge));
    vertices_.reset(rhi_->newBuffer(request_.content.oblique() ? QRhiBuffer::Dynamic : QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer,
                                    16 * sizeof(float)));
    uniforms_.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(Uniforms)));
    if (!sampler_->create() || !vertices_->create() || !uniforms_->create()) return false;
    target_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(output_.get()))));
    pass_.reset(target_->newCompatibleRenderPassDescriptor());
    target_->setRenderPassDescriptor(pass_.get());
    if (!target_->create()) return false;
    using B = QRhiShaderResourceBinding;
    bindings_.reset(rhi_->newShaderResourceBindings());
    if (request_.content.oblique())
        bindings_->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, uniforms_.get()),
                                B::sampledTexture(1, B::FragmentStage, colors_.get(), sampler_.get())});
    else
        bindings_->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, uniforms_.get()),
                                B::sampledTexture(1, B::FragmentStage, colors_.get(), sampler_.get()),
                                B::sampledTexture(2, B::FragmentStage, surfaces_.get(), sampler_.get()),
                                B::sampledTexture(3, B::FragmentStage, table_.get(), sampler_.get()),
                                B::sampledTexture(4, B::FragmentStage, overview_.get(), sampler_.get()),
                                B::sampledTexture(5, B::FragmentStage, palette_.get(), sampler_.get())});
    if (!bindings_->create()) return false;
    const auto vert = shader(terrainVertexShader());
    const auto frag =
        request_.content.oblique() ? shader(obliqueFragmentShader()) : shader(terrainFragmentShader(terrainLighting(settings_)));
    if (!vert.isValid() || !frag.isValid()) return false;
    pipeline_.reset(rhi_->newGraphicsPipeline());
    pipeline_->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    pipeline_->setShaderStages({{QRhiShaderStage::Vertex, vert}, {QRhiShaderStage::Fragment, frag}});
    QRhiVertexInputLayout layout;
    layout.setBindings({{4 * sizeof(float)}});
    layout.setAttributes({{0, 0, QRhiVertexInputAttribute::Float2, 0}, {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)}});
    pipeline_->setVertexInputLayout(layout);
    pipeline_->setShaderResourceBindings(bindings_.get());
    pipeline_->setRenderPassDescriptor(pass_.get());
    return pipeline_->create();
}

QVector<QPoint> OffscreenRenderer::regionsFor(QPoint offset) const {
    auto visible = request_.blockRect(QRect(offset, size_).intersected(QRect({}, request_.size)));
    const auto projection = oblique::projection(request_.content.filter, request_.content.filter.cave_mode_);
    const int pad = request_.content.oblique() ? 2 : margin_;
    visible.adjust(-pad, -pad, pad, pad);
    auto bounds = request_.content.oblique() ? projection.sourceBounds(visible) : visible;
    const QRect regions = QRectF(bounds.topLeft() / regionBlocks, bounds.size() / regionBlocks).toAlignedRect();
    QVector<QPoint> keys;
    for (int z = regions.top(); z <= regions.bottom(); ++z)
        for (int x = regions.left(); x <= regions.right(); ++x) {
            QPoint p(x, z);
            if (request_.content.oblique()) {
                if (!request_.selection.isEmpty() &&
                    !request_.selection.intersects(QRect(p * constant::RW, QSize(constant::RW, constant::RW))))
                    continue;
                if (!projection.bounds({QPointF(p) * regionBlocks, QSizeF(regionBlocks, regionBlocks)}).intersects(visible)) continue;
            }
            keys.append(p);
        }
    if (request_.content.oblique())
        std::sort(keys.begin(), keys.end(),
                  [](QPoint a, QPoint b) { return std::pair(a.x() + a.y(), a.x()) < std::pair(b.x() + b.y(), b.x()); });
    return keys;
}

void OffscreenRenderer::schedule(QPoint p) {
    if (pending_.contains(p) || cache_.contains(p) || progress_.canceled) return;
    const region_pos pos{p.x() * constant::RW, p.y() * constant::RW, request_.content.dimension};
    if (loader_.chunkCoordsReady() && loader_.preloadAllChunkCoords() &&
        !loader_.chunkCoords().containsAnyChunk(pos.x, pos.z, pos.dim, constant::RW))
        return;
    ++baked_;
    pending_.insert(p, QtConcurrent::run(&workers_, [this, pos] {
                        if (progress_.canceled) return TerrainTileSnapshot{};
                        QElapsedTimer timer;
                        timer.start();
                        auto timing = qScopeGuard([&] { bakeNs_.fetch_add(timer.nsecsElapsed(), std::memory_order_relaxed); });
                        const TerrainTileRequest req{request_.content.oblique() ? 1 : lod_, request_.content.layer, true,
                                                     request_.content.oblique() ? TerrainProjection::Oblique : TerrainProjection::TopDown};
                        return bakeRegion(loader_, pos, request_.content.filter, req, request_.style, RegionBakeMode::TerrainOnly,
                                          &progress_.canceled, request_.selection, request_.blockClip, progress_.timings)
                            .tile;
                    }));
}

void OffscreenRenderer::prefetch(QPoint offset) {
    if (!sequential_) return;
    offset.rx() += size_.width();
    if (offset.x() >= request_.size.width()) offset = QPoint(0, offset.y() + size_.height());
    if (offset.y() >= request_.size.height() || outsideSelection(offset)) return;
    for (auto p : regionsFor(offset)) {
        if (pending_.size() >= workers_.maxThreadCount() || progress_.canceled) break;
        if (!request_.content.oblique()) {
            const auto& slot = slots_[slotIndex(p)];
            if (slot.occupied && slot.region == p) continue;
        }
        schedule(p);
    }
}

bool OffscreenRenderer::consume(const QVector<QPoint>& keys, const std::function<void(QPoint, const TerrainTileSnapshot&)>& use) {
    qsizetype ahead = 0;
    for (auto p : keys) {
        if (progress_.canceled) return false;
        while (ahead < keys.size() && pending_.size() < workers_.maxThreadCount() * 2) schedule(keys[ahead++]);
        if (auto* cached = cache_.object(p)) {
            ++hits_;
            if (cached->has_chunks) use(p, *cached);
            continue;
        }
        if (!pending_.contains(p)) schedule(p);
        if (!pending_.contains(p)) continue;
        TerrainTileSnapshot tile;
        QElapsedTimer timer;
        timer.start();
        try {
            tile = pending_.take(p).result();
        } catch (...) {
            failure_ = tr("Some terrain regions could not be read.");
            return false;
        }
        waitNs_ += timer.nsecsElapsed();
        if (progress_.canceled) return false;
        if (tile.has_chunks) {
            if (tile.color.isNull() || (!request_.content.oblique() && tile.surface.isNull())) return false;
            use(p, tile);
        }
        const auto cost = 256 + tile.color.sizeInBytes() + tile.surface.sizeInBytes();
        cache_.insert(p, new TerrainTileSnapshot(std::move(tile)), cost);
    }
    return true;
}

bool OffscreenRenderer::renderOblique(QPoint offset, QImage& strip) {
    const auto world = request_.blockRect(QRect(offset, size_));
    const auto start = world.topLeft() / oblique::pixelScale;
    // Preserve the shader's 2x1 triangle pairs and alternating diagonals across tiles.
    const QPoint base(4 * qFloor(start.x() / 4) - 4, 2 * qFloor(start.y() / 2) - 2);
    QImage native(nativeSize_, QImage::Format_ARGB32_Premultiplied);
    if (native.isNull()) return false;
    native.fill(request_.output.transparent ? Qt::transparent : Qt::white);
    QPainter painter(&native);
    bool painted = false;
    if (!consume(regionsFor(offset), [&](QPoint p, const TerrainTileSnapshot& tile) {
            const QPoint at = oblique::project(QPointF(p) * regionBlocks).toPoint() + tile.color.offset() - base;
            if (!native.rect().intersects(QRect(at, tile.color.size()))) return;
            painter.drawImage(at, tile.color);
            painted = true;
        }))
        return false;
    painter.end();
    if (!painted) {
        ++skipped_;
        return true;
    }
    prefetch(offset);
    const QPointF local = start - base;
    const float u = local.x() / native.width(), v = local.y() / native.height();
    const float right = (local.x() + world.width() / oblique::pixelScale) / native.width();
    const float bottom = (local.y() + world.height() / oblique::pixelScale) / native.height();
    const float y = rhi_->isYUpInNDC() != rhi_->isYUpInFramebuffer() ? 1.f : -1.f;
    const float vertices[] = {-1, y, u, v, 1, y, right, v, -1, -y, u, bottom, 1, -y, right, bottom};
    Uniforms uniforms;
    uniforms.body.view = {float(native.width()), float(native.height()), 1.f, 0.f};
    native.convertTo(QImage::Format_RGBA8888);
    if (native.isNull()) return false;
    QRhiCommandBuffer* cb = nullptr;
    if (rhi_->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) return false;
    auto* updates = rhi_->nextResourceUpdateBatch();
    updates->updateDynamicBuffer(vertices_.get(), 0, sizeof(vertices), vertices);
    updates->updateDynamicBuffer(uniforms_.get(), 0, sizeof(uniforms), &uniforms);
    updates->uploadTexture(colors_.get(), native);
    return draw(cb, updates, offset, strip);
}

bool OffscreenRenderer::prepare(QRect regions, QPoint origin, QImage& page, QVector<QRhiTextureUploadEntry>& colors,
                                QVector<QRhiTextureUploadEntry>& surfaces) {
    if (regions.width() > pitch_ || regions.height() > pitch_) return false;
    QVector<QPoint> keys;
    for (int z = regions.top(); z <= regions.bottom(); ++z)
        for (int x = regions.left(); x <= regions.right(); ++x) {
            QPoint p(x, z);
            auto& slot = slots_[slotIndex(p)];
            if (slot.occupied && slot.region == p) continue;
            slot = {p, true, true};
            keys.append(p);
        }
    if (!consume(keys, [&](QPoint p, const TerrainTileSnapshot& tile) {
            int i = slotIndex(p);
            slots_[i].empty = false;
            colors.append(QRhiTextureUploadEntry(i, 0, QRhiTextureSubresourceUploadDescription(tile.color)));
            surfaces.append(QRhiTextureUploadEntry(i, 0, QRhiTextureSubresourceUploadDescription(tile.surface)));
        }))
        return false;
    page.fill(0);
    for (int i = 0; i < slots_.size(); ++i) {
        const auto& slot = slots_[i];
        if (!slot.occupied || !regions.contains(slot.region)) continue;
        const QPoint local = slot.region - origin;
        auto* entry = page.scanLine(local.y() & (pageSide - 1)) + 4 * (local.x() & (pageSide - 1));
        writeTerrainPage(entry, local, slot.empty ? -1 : i);
    }
    return !progress_.canceled;
}

bool OffscreenRenderer::render(QPoint offset, QImage& strip) {
    if (request_.content.oblique()) return renderOblique(offset, strip);
    if (outsideSelection(offset)) {
        ++skipped_;
        return true;
    }
    const QRect pixels(offset, size_);
    const auto clipped = pixels.intersected(QRect({}, request_.size));
    const auto world = request_.blockRect(pixels);
    const auto visible = request_.blockRect(clipped);
    const auto extended = visible.adjusted(-margin_, -margin_, margin_, margin_);
    const QRect regions = QRectF(extended.topLeft() / regionBlocks, extended.size() / regionBlocks).toAlignedRect();
    // Local coordinates preserve sub-block precision even at distant world positions.
    const QPoint origin = regions.topLeft();
    QImage page(pageSide, pageSide, QImage::Format_RGBA8888);
    QVector<QRhiTextureUploadEntry> colors, surfaces;
    if (!prepare(regions, origin, page, colors, surfaces)) return false;

    if (request_.output.transparent && std::none_of(slots_.cbegin(), slots_.cend(), [&](const Slot& slot) {
            return slot.occupied && !slot.empty && regions.contains(slot.region);
        })) {
        ++skipped_;
        return true;
    }
    prefetch(offset);
    const bool light = request_.style.tileColorScheme == QStringLiteral("light");
    QColor checker = light ? QColor(255, 255, 255) : QColor(20, 20, 20);
    checker.setAlpha(request_.output.transparent ? 0 : 255);
    Uniforms uniforms;
    uniforms.body =
        terrainUniforms(settings_, request_.content.layer, request_.output.pixelsPerChunk, request_.output.pixelsPerChunk / 16.0,
                        world.translated(-QPointF(origin) * regionBlocks), lod_, texels_, pageSide, request_.content.transparentVoid,
                        request_.content.outline, checker, light ? QColor(238, 238, 238) : QColor(40, 40, 40), false, {});
    QRhiCommandBuffer* cb = nullptr;
    if (rhi_->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) return false;
    auto* updates = rhi_->nextResourceUpdateBatch();
    const int level = std::countr_zero(unsigned(lod_));
    if (first_) {
        // Map UV row zero to the first row returned by the native readback API.
        const float y = rhi_->isYUpInNDC() != rhi_->isYUpInFramebuffer() ? 1.f : -1.f;
        const float vertices[] = {-1, y, 0, 0, 1, y, 1, 0, -1, -y, 0, 1, 1, -y, 1, 1};
        updates->uploadStaticBuffer(vertices_.get(), vertices);
        updates->uploadTexture(palette_.get(), TerrainTiles::biomePaletteImage());
        QImage blank(pageSide, pageSide, QImage::Format_RGBA8888);
        blank.fill(0);
        updates->uploadTexture(overview_.get(), blank.copy(0, 0, 1, 1));
        for (int i = 0; i < levels; ++i)
            if (i != level)
                updates->uploadTexture(table_.get(), QRhiTextureUploadDescription(
                                                         QRhiTextureUploadEntry(i, 0, QRhiTextureSubresourceUploadDescription(blank))));
        first_ = false;
    }
    updates->updateDynamicBuffer(uniforms_.get(), 0, sizeof(uniforms), &uniforms);
    const auto upload = [&](QRhiTexture* texture, const QVector<QRhiTextureUploadEntry>& entries) {
        if (entries.isEmpty()) return;
        QRhiTextureUploadDescription desc;
        desc.setEntries(entries.begin(), entries.end());
        updates->uploadTexture(texture, desc);
    };
    upload(colors_.get(), colors);
    upload(surfaces_.get(), surfaces);
    updates->uploadTexture(table_.get(),
                           QRhiTextureUploadDescription(QRhiTextureUploadEntry(level, 0, QRhiTextureSubresourceUploadDescription(page))));
    return draw(cb, updates, offset, strip);
}

bool OffscreenRenderer::draw(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch* updates, QPoint offset, QImage& strip) {
    QElapsedTimer timer;
    timer.start();
    cb->beginPass(target_.get(), Qt::transparent, {1.f, 0}, updates);
    cb->setGraphicsPipeline(pipeline_.get());
    cb->setViewport({0, 0, float(size_.width()), float(size_.height())});
    cb->setShaderResources(bindings_.get());
    const QRhiCommandBuffer::VertexInput input(vertices_.get(), 0);
    cb->setVertexInput(0, 1, &input);
    cb->draw(4);
    QRhiReadbackResult result;
    auto* reads = rhi_->nextResourceUpdateBatch();
    reads->readBackTexture(QRhiReadbackDescription(output_.get()), &result);
    const auto commands = progress_.timings ? timer.nsecsElapsed() : 0;
    cb->endPass(reads);
    if (rhi_->endOffscreenFrame() != QRhi::FrameOpSuccess || result.pixelSize != size_ ||
        result.data.size() != size_.width() * size_.height() * 4)
        return false;
    const auto elapsed = timer.nsecsElapsed();
    gpuNs_ += elapsed;
    if (auto* stats = progress_.timings) {
        stats->drawCommands += commands;
        stats->submitReadback += elapsed - commands;
    }
    const QImage image(reinterpret_cast<const uchar*>(result.data.constData()), size_.width(), size_.height(), QImage::Format_RGBA8888);
    QPainter painter(&strip);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    const QPoint origin = imageOrigin_;
    if (!request_.content.oblique() && !request_.selection.isEmpty()) {
        const auto visible = request_.blockRect(QRect(offset, size_).intersected(QRect({}, request_.size)));
        const QRect chunks = QRectF(visible.topLeft() / 16, visible.size() / 16).toAlignedRect();
        QRegion mask;
        const QPoint base = request_.selection.boundingRect().topLeft();
        for (const auto& rect : request_.selection.intersected(chunks))
            mask += QRect((rect.topLeft() - base) * request_.output.pixelsPerChunk - origin, rect.size() * request_.output.pixelsPerChunk);
        if (mask.isEmpty()) return true;
        painter.setClipRegion(mask);
    }
    painter.drawImage(offset - origin, image);
    return true;
}

QString OffscreenRenderer::renderInto(QPoint origin, QImage& image) {
    imageOrigin_ = origin;
    for (int y = 0; y < image.height(); y += size_.height()) {
        for (int x = 0; x < image.width(); x += size_.width()) {
            if (progress_.canceled) return {};
            if (!render(origin + QPoint(x, y), image))
                return failure_.isEmpty() ? tr("Failed to render or read back the terrain.") : failure_;
            if (sequential_) {
                progress_.renderedPixels +=
                    qint64(std::min(size_.width(), image.width() - x)) * std::min(size_.height(), image.height() - y);
                const double part = double(std::min(x + size_.width(), image.width())) / image.width();
                progress_.report(99.0 * (origin.y() + part * image.height()) / request_.size.height());
            }
        }
    }
    return {};
}

void OffscreenRenderer::logTimings() const {
    if (progress_.timings) progress_.timings->bakeWait += waitNs_;
    LOG_F(INFO,
          "Map render %dx%d %s: aggregate bake=%lld ms, bake wait=%lld ms, draw/readback=%lld ms, regions=%lld, cache hits=%lld, "
          "skipped=%lld",
          request_.size.width(), request_.size.height(), request_.content.oblique() ? "oblique" : "flat", bakeNs_.load() / 1000000,
          waitNs_ / 1000000, gpuNs_ / 1000000, baked_, hits_, skipped_);
}

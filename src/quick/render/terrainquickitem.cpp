#include "terrainquickitem.h"

#include <rhi/qrhi.h>

#include <QClipboard>
#include <QColor>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QSGNode>
#include <QSGRendererInterface>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

#include "base/config.h"
#include "controller/mapcontroller.h"
#include "render/terraindataprovider.h"
#include "render/terraintiles.h"

TerrainQuickItem::TerrainQuickItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    connect(this, &QQuickItem::windowChanged, this, [this](QQuickWindow* newWindow) {
        connectFrameTimings(metricsEnabled() ? newWindow : nullptr);
        if (newWindow) update();
    });
    lod_settle_timer_.setSingleShot(true);
    lod_settle_timer_.setInterval(120);
    connect(&lod_settle_timer_, &QTimer::timeout, this, [this] {
        syncViewState(true);
        update();
    });
    metrics_timer_.setInterval(250);
    connect(&metrics_timer_, &QTimer::timeout, this, &TerrainQuickItem::refreshMetrics);
    input_probe_timer_.setInterval(16);
    input_probe_timer_.setTimerType(Qt::PreciseTimer);
    connect(&input_probe_timer_, &QTimer::timeout, this, [this] {
        const double elapsed = input_probe_clock_.nsecsElapsed() / 1.0e6;
        input_probe_clock_.start();
        timings_->recordGuiTimerSlip(std::max(0.0, elapsed - input_probe_timer_.interval()));
    });
}

void TerrainQuickItem::componentComplete() {
    QQuickItem::componentComplete();
    syncViewState();
    update();
}

void TerrainQuickItem::setDragActive(bool active) {
    if (!metricsEnabled()) return;
    timings_->setDragActive(active);
    if (active) {
        input_probe_clock_.start();
        input_probe_timer_.start();
    } else {
        input_probe_timer_.stop();
    }
}

bool TerrainQuickItem::eventFilter(QObject* watched, QEvent* event) {
    if (metricsEnabled() && watched == input_window_ && event->type() == QEvent::MouseMove) {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->buttons() & (Qt::LeftButton | Qt::MiddleButton)) timings_->pointerEventReceived();
    }
    return QQuickItem::eventFilter(watched, event);
}

void TerrainQuickItem::copyDebugText(const QString& text) const {
    if (auto* clipboard = QGuiApplication::clipboard()) clipboard->setText(text);
}

void TerrainQuickItem::connectFrameTimings(QQuickWindow* newWindow) {
    if (input_window_) input_window_->removeEventFilter(this);
    input_window_ = newWindow;
    if (input_window_) input_window_->installEventFilter(this);
    for (const auto& connection : frame_connections_) disconnect(connection);
    frame_connections_.clear();
    if (!newWindow) return;
    // These callbacks run directly on the render thread; no queued GUI delivery
    // is included in their timestamps. Frame interval also includes idle time.
    struct FrameClock {
        std::shared_ptr<RenderTimings> owner;
        QElapsedTimer interval;
        QElapsedTimer frame_elapsed;
        std::unique_ptr<RenderTimingScope> frame;
        std::unique_ptr<RenderTimingScope> stage;
        std::unique_ptr<RenderTimingScope> render_detail;
        bool graphics_reported{false};
    };
    const auto clock = std::make_shared<FrameClock>();
    clock->owner = timings_;
    const auto timings = timings_;
    frame_connections_.append(connect(
        newWindow, &QQuickWindow::beforeFrameBegin, this,
        [clock, timings] {
            clock->render_detail.reset();
            clock->stage.reset();
            clock->frame.reset();
            clock->frame_elapsed.start();
            clock->frame = std::make_unique<RenderTimingScope>(timings.get(), QStringLiteral("Render frame CPU"));
            clock->stage = std::make_unique<RenderTimingScope>(timings.get(), QStringLiteral("Begin / acquire"));
        },
        Qt::DirectConnection));
    frame_connections_.append(connect(
        newWindow, &QQuickWindow::beforeSynchronizing, this,
        [clock, timings] {
            if (clock->stage) clock->stage->next(QStringLiteral("Scene graph sync"));
        },
        Qt::DirectConnection));
    frame_connections_.append(connect(
        newWindow, &QQuickWindow::afterSynchronizing, this,
        [clock, timings] {
            if (clock->stage) clock->stage->next(QStringLiteral("Render preparation"));
        },
        Qt::DirectConnection));
    frame_connections_.append(connect(
        newWindow, &QQuickWindow::beforeRendering, this,
        [clock, timings] {
            if (clock->stage) {
                clock->stage->next(QStringLiteral("Render CPU"));
                clock->render_detail = std::make_unique<RenderTimingScope>(timings.get(), QStringLiteral("Prepare / upload resources"));
            }
        },
        Qt::DirectConnection));
    frame_connections_.append(connect(
        newWindow, &QQuickWindow::beforeRenderPassRecording, this,
        [clock, timings] {
            if (clock->render_detail) clock->render_detail->next(QStringLiteral("Record draw commands"));
        },
        Qt::DirectConnection));
    frame_connections_.append(connect(
        newWindow, &QQuickWindow::afterRenderPassRecording, this,
        [clock, timings] {
            if (clock->render_detail) clock->render_detail->next(QStringLiteral("Render finalization"));
        },
        Qt::DirectConnection));
    frame_connections_.append(connect(
        newWindow, &QQuickWindow::afterRendering, this,
        [clock, timings, newWindow] {
            clock->render_detail.reset();
            // D3D11 executes recorded commands here as part of endFrame(), before
            // Present(). This interval is not exclusively display/vsync waiting.
            if (clock->stage) clock->stage->next(QStringLiteral("Execute / present"));
            // Query only completed work; never stall the GPU to obtain a timestamp.
            auto* renderer = newWindow->rendererInterface();
            if (!clock->graphics_reported) {
                auto* rhi = static_cast<QRhi*>(renderer->getResource(newWindow, QSGRendererInterface::RhiResource));
                if (rhi) {
                    timings->setGraphicsInfo(QStringLiteral("%1 | %2").arg(QString::fromLatin1(rhi->backendName()),
                                                                           QString::fromUtf8(rhi->driverInfo().deviceName)));
                    clock->graphics_reported = true;
                }
            }
            auto* swapchain = static_cast<QRhiSwapChain*>(renderer->getResource(newWindow, QSGRendererInterface::RhiSwapchainResource));
            if (swapchain) {
                if (auto* commands = swapchain->currentFrameCommandBuffer()) {
                    timings->recordGpuTime(commands->lastCompletedGpuTime() * 1000.0);
                }
            }
        },
        Qt::DirectConnection));
    frame_connections_.append(connect(
        newWindow, &QQuickWindow::afterFrameEnd, this,
        [this, clock, timings] {
            if (!clock->frame) return;
            timings->dragFrameSubmitted();
            timings->refillFrameSubmitted();
            if (clock->frame_elapsed.isValid()) {
                timings->recordFrameUploadPeak(clock->frame_elapsed.nsecsElapsed() / 1.0e6,
                                               frame_uploaded_tiles_.exchange(0, std::memory_order_relaxed),
                                               frame_upload_lod_.load(std::memory_order_relaxed));
            }
            clock->render_detail.reset();
            clock->stage.reset();
            clock->frame.reset();
            if (clock->interval.isValid()) timings->recordFrameInterval(clock->interval.nsecsElapsed() / 1.0e6);
            clock->interval.start();
        },
        Qt::DirectConnection));
}

void TerrainQuickItem::setMetricsEnabled(bool enabled) {
    if (metricsEnabled() == enabled) return;
    metrics_enabled_.store(enabled, std::memory_order_relaxed);
    if (enabled) {
        timings_->reset();
        refreshMetrics();
        metrics_timer_.start();
        connectFrameTimings(window());
        if (provider_) provider_->setTimings(timings_);
    } else {
        input_probe_timer_.stop();
        timings_->setDragActive(false);
        metrics_timer_.stop();
        connectFrameTimings(nullptr);
        frame_uploaded_tiles_.store(0, std::memory_order_relaxed);
        if (provider_) provider_->setTimings({});
    }
    update();
    emit metricsEnabledChanged();
}

void TerrainQuickItem::setCheckerColor(const QColor& color) {
    if (!color.isValid() || checker_color_ == color) return;
    checker_color_ = color;
    emit checkerColorChanged();
    update();
}

void TerrainQuickItem::setCheckerAlternateColor(const QColor& color) {
    if (!color.isValid() || checker_alternate_color_ == color) return;
    checker_alternate_color_ = color;
    emit checkerAlternateColorChanged();
    update();
}

void TerrainQuickItem::setTerrainOutline(bool enabled) {
    if (terrain_outline_ == enabled) return;
    terrain_outline_ = enabled;
    emit terrainOutlineChanged();
    update();
}

void TerrainQuickItem::refreshMetrics() {
    timing_text_ = timings_->toString();
    const auto& gpu = render_settings_.gpu;
    timing_text_ += tr("\nAO %1 | Shadows %2 | Bevel %3")
                        .arg(gpu.ao_strength, 0, 'f', 2)
                        .arg(gpu.shadow_strength, 0, 'f', 2)
                        .arg(gpu.bevel_strength, 0, 'f', 2);
    frames_per_second_ = timings_->framesPerSecond();
    display_metrics_ = published_metrics_;
    timing_text_ += QStringLiteral("\nTerrain uploads: %1 pieces | %2 commands | %3 KiB | prep %4 ms | %5 waiting")
                        .arg(display_metrics_.uploadedTiles)
                        .arg(display_metrics_.uploadCommands)
                        .arg(display_metrics_.uploadBytes / 1024.0, 0, 'f', 1)
                        .arg(display_metrics_.uploadPrepMs, 0, 'f', 2)
                        .arg(display_metrics_.loadingSlots);
    emit metricsChanged();
}

void TerrainQuickItem::setController(MapController* controller) {
    if (controller_ == controller) return;
    if (controller_) disconnect(controller_, nullptr, this, nullptr);
    controller_ = controller;
    if (controller_) {
        connect(controller_, &MapController::stateChanged, this, [this] {
            syncViewState();
            update();
        });
        connect(controller_, &MapController::cameraMoved, this, [this] {
            if (metricsEnabled()) timings_->dragCameraUpdated();
            syncViewState();
            update();
        });
        connect(controller_, &MapController::dimensionChanged, this, [this] {
            syncViewState();
            update();
        });
        connect(controller_, &MapController::worldStateChanged, this, [this] {
            syncViewState();
            update();
        });
        syncAttachedProvider();
    }
    emit controllerChanged();
    requestWindowRepaint();
}

void TerrainQuickItem::setProvider(TerrainDataProvider* provider) {
    if (provider_ == provider) return;
    if (provider_) {
        disconnect(provider_, nullptr, this, nullptr);
        // The provider outlives the active renderer. Detach its debug sink so
        // background work can never be reported as part of another world.
        provider_->setTimings({});
    }
    // Tile hand-offs are keyed by region and dimension, which two worlds can
    // share. They must never survive a session switch or a queued tile from the
    // old world could be uploaded into the new world's atlas.
    oblique_ = {};
    tile_delivery_.clear();
    render_reset_generation_.fetch_add(1, std::memory_order_acq_rel);
    timings_->reset();
    if (has_data_) {
        has_data_ = false;
        emit hasDataChanged();
    }
    provider_ = provider;
    created_tile_layers_.store(0);
    if (provider_) {
        const auto& settings = provider_->settings();
        render_settings_ = TerrainRenderSettingsSnapshot(settings.renderStyle, settings.gpuHighDetailMap);
        provider_->setTimings(metricsEnabled() ? timings_ : std::shared_ptr<RenderTimings>{});
    }
    request_.blocksPerTexel = 1;
    candidate_blocks_per_texel_ = 1;
    lod_settle_timer_.stop();
    if (provider_) {
        connect(provider_, &TerrainDataProvider::regionsInvalidated, this, [this](const QRegion& chunks, int dimension) {
            tile_delivery_.invalidate(chunks, dimension);
            update();
        });
        connect(provider_, &TerrainDataProvider::tilesReset, this, [this] {
            oblique_ = {};
            tile_delivery_.clear();
            update();
        });
        connect(provider_, &TerrainDataProvider::overviewReady, this, [this](const QImage& image, const QRect& chunks, int dimension) {
            if (!image.isNull() && dimension != camera_.dimension) return;
            tile_delivery_.setOverview(image, chunks, dimension);
            if (!image.isNull() && !has_data_) {
                has_data_ = true;
                emit hasDataChanged();
            }
            update();
        });
        connect(provider_, &TerrainDataProvider::tileReady, this,
                [this](int regionX, int regionZ, int dimension, int blocks_per_texel, int layer, const QImage& color, const QImage& surface,
                       bool hasChunks) {
                    // This runs on the GUI thread, where the provider drives the
                    // shared scheduler. Only the finished tiles cross over to the
                    // scene-graph render thread, which just uploads them. A baked
                    // region whose surface is all void stays in the empty set.
                    if (hasChunks && !has_data_) {
                        has_data_ = true;
                        emit hasDataChanged();
                    }
                    // Overview mode draws the aggregated overview image, not tiles.
                    if (!request_.overview && blocks_per_texel == provider_->blocksPerTexel())
                        queueArrayRegionPiece(regionX, regionZ, dimension, blocks_per_texel, layer, color, surface, !hasChunks);
                    // QQuickItem::update() already coalesces to one scene-graph
                    // frame. A whole-window update plus a zero-delay timer per
                    // tile turns a region refill into an event storm.
                    update();
                });
        connect(provider_, &TerrainDataProvider::windowRefilled, this, [this](int, quint64, const QRect&, int, int) {
            if (camera_.oblique) return;
            QTimer::singleShot(1500, this, [this, source = provider_, request = request_] {
                if (provider_ && provider_ == source && request_ == request)
                    provider_->prefetchCoarserLevels(terrain_render_config::prefetch_lod_levels);
            });
            update();
        });
        connect(provider_, &TerrainDataProvider::regionEmpty, this,
                [this](int regionX, int regionZ, int dimension, int blocksPerTexel, int layer) {
                    queueArrayRegionPiece(regionX, regionZ, dimension, blocksPerTexel, layer, QImage(), QImage(), true);
                    update();
                });
        syncAttachedProvider();
    }
    emit providerChanged();
    requestWindowRepaint();
}

void TerrainQuickItem::syncAttachedProvider() {
    if (!controller_ || !provider_ || &controller_->settings() != &provider_->settings()) return;
    controller_->setTerrainLayerBudget(created_tile_layers_.load());
    const auto previous = provider_->viewport();
    syncViewState();
    // A reused viewport retains deliveries the new consumer has never seen.
    if (provider_->isActive() && (previous.canReuseWith(request_) || (previous.overview && request_.overview))) provider_->redeliver();
}

void TerrainQuickItem::syncViewState(bool settled) {
    const RenderTimingScope timing(metricsEnabled() ? timings_.get() : nullptr, QStringLiteral("Camera / viewport GUI"));
    if (!controller_ || !provider_ || &controller_->settings() != &provider_->settings()) return;

    const MapCameraState camera = controller_->cameraState();
    if (camera.oblique) {
        oblique_selection_ = controller_->rectangularSelection();
        oblique_selection_color_ = QColor(controller_->settings().mapSelectionColor);
    }
    if (camera.oblique != camera_.oblique || (camera.oblique && (camera.dimension != camera_.dimension || camera.layer != camera_.layer))) {
        oblique_ = {};
        tile_delivery_.clear();
    }
    if (camera_ != camera) camera_ = camera;
    const int created = created_tile_layers_.load(std::memory_order_acquire);
    const int budget = render_settings_.tileLayers();
    const TerrainViewport viewport{camera_, size(), render_settings_, created > 0 ? std::min(created, budget) : budget,
                                   provider_->overviewEnabled()};
    const int wanted = camera_.oblique ? 1 : viewport.blocksPerTexelFor();
    int level = request_.blocksPerTexel;
    // Zooming out needs coverage immediately. Delay only finer levels.
    if (camera_.oblique || wanted >= level || (settled && wanted == candidate_blocks_per_texel_)) {
        lod_settle_timer_.stop();
        level = wanted;
    } else if (wanted != candidate_blocks_per_texel_ || !lod_settle_timer_.isActive()) {
        lod_settle_timer_.start();
    }
    candidate_blocks_per_texel_ = wanted;
    const auto next = viewport.request(level);
    tile_delivery_.changeRequest(request_, next);
    request_ = next;
    provider_->setViewport(request_);
    transparent_void_ = controller_->transparentVoid();
}

void TerrainQuickItem::requestWindowRepaint() {
    update();
    if (auto* currentWindow = window()) {
        currentWindow->update();
        // A new scene graph may not exist until the next event-loop pass, so
        // repeat the request once the window has had a chance to create it.
        QTimer::singleShot(0, this, [this] {
            if (auto* queuedWindow = window()) queuedWindow->update();
        });
    }
}

void TerrainQuickItem::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemSceneChange && window()) requestWindowRepaint();
}

void TerrainQuickItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        syncViewState();
        update();
    }
}

void TerrainQuickItem::queueArrayRegionPiece(int regionX, int regionZ, int dimension, int blocksPerTexel, int layer, const QImage& color,
                                             const QImage& surface, bool empty) {
    const int bp = std::max(1, blocksPerTexel);
    const int regionIndexX = terrainFloorDiv(regionX, constant::RW);
    const int regionIndexZ = terrainFloorDiv(regionZ, constant::RW);
    if (request_.overview || dimension != request_.dimension || layer != request_.layer || bp != request_.blocksPerTexel ||
        !request_.regions.contains(regionIndexX, regionIndexZ))
        return;
    if (request_.projection == TerrainProjection::Oblique) {
        tile_delivery_.pushTile({{1, regionIndexX, regionIndexZ, dimension, layer}, color, surface, {}, empty});
        return;
    }
    // Coarse snapshots occupy only 128 / bp pixels. Pack bp x bp canonical
    // regions into one layer instead of magnifying every region to 128 pixels.
    const int pixels = terrain_render_config::region_blocks / bp;
    // TerrainTiles already produces correctly sized RGBA8888 images. Retain
    // their shared storage until upload, and no pixels for empty deliveries.
    Q_ASSERT(empty || (color.size() == QSize(pixels, pixels) && surface.size() == color.size() &&
                       color.format() == QImage::Format_RGBA8888 && surface.format() == QImage::Format_RGBA8888));
    const int groupX = terrainFloorDiv(regionIndexX, bp);
    const int groupZ = terrainFloorDiv(regionIndexZ, bp);
    const TerrainWorldTileKey key{bp, groupX, groupZ, dimension, layer};
    const QPoint destination((regionIndexX - groupX * bp) * pixels, (regionIndexZ - groupZ * bp) * pixels);
    tile_delivery_.pushTile({key, empty ? QImage{} : color, empty ? QImage{} : surface, destination, empty});
}

void TerrainQuickItem::setObliqueGrid(const QColor& color) {
    if (oblique_grid_ == color) return;
    oblique_grid_ = color;
    emit obliqueGridChanged();
    update();
}

QVariantMap TerrainQuickItem::obliqueBlockAt(QPointF point) const {
    if (!camera_.oblique || !controller_ || !provider_) return {};
    const auto hit = oblique_.pick(point);
    if (!hit) return {};
    return {{"blockX", hit->x},
            {"blockY", hit->y},
            {"blockZ", hit->z},
            {"chunkX", terrainFloorDiv(hit->x, 16)},
            {"chunkZ", terrainFloorDiv(hit->z, 16)},
            {"dimension", camera_.dimension}};
}

QSGNode* TerrainQuickItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) {
    const RenderTimingScope timing(metricsEnabled() ? timings_.get() : nullptr, QStringLiteral("Map update"));
    if (!provider_ || !controller_ || &controller_->settings() != &provider_->settings() || !window()) {
        delete oldNode;
        top_down_.reset();
        oblique_ = {};
        showing_oblique_ = false;
        return nullptr;
    }
    const auto generation = render_reset_generation_.load(std::memory_order_acquire);
    const TerrainFrameState frame{
        camera_,        request_,   render_settings_, transparent_void_,        window(),         size(),
        tile_delivery_, generation, checker_color_,   checker_alternate_color_, terrain_outline_, metricsEnabled() ? timings_ : nullptr};
    if (showing_oblique_ != frame.camera.oblique) {
        delete oldNode;
        oldNode = nullptr;
        top_down_.reset();
        oblique_ = {};
        showing_oblique_ = frame.camera.oblique;
    } else if (showing_oblique_ && !oldNode) {
        QMetaObject::invokeMethod(
            this,
            [this] {
                if (provider_ && provider_->isActive() && camera_.oblique) provider_->redeliver();
            },
            Qt::QueuedConnection);
    }
    if (showing_oblique_) {
        bool repaint = false;
        auto* node = oblique_.render(oldNode, frame, repaint, oblique_grid_, oblique_selection_, oblique_selection_color_);
        QMetaObject::invokeMethod(this, &TerrainQuickItem::obliqueFrameChanged, Qt::QueuedConnection);
        if (repaint) update();
        return node;
    }
    TopDownResult result;
    auto* node = top_down_.render(oldNode, frame, result);
    const bool budgetChanged = result.createdLayers && created_tile_layers_.exchange(result.createdLayers) != result.createdLayers;
    if (budgetChanged || result.redeliver) {
        QMetaObject::invokeMethod(
            this,
            [this, generation, budgetChanged, redeliver = result.redeliver] {
                if (generation != render_reset_generation_.load() || !provider_ || !controller_ ||
                    &controller_->settings() != &provider_->settings())
                    return;
                if (budgetChanged) controller_->setTerrainLayerBudget(created_tile_layers_.load());
                syncViewState();
                if (redeliver && provider_->isActive()) provider_->redeliver();
                update();
            },
            Qt::QueuedConnection);
    }
    if (result.repaint) update();
    if (result.rendered) {
        if (frame.timings) {
            published_metrics_ = result.metrics;
            frame_uploaded_tiles_.fetch_add(result.metrics.uploadedTiles, std::memory_order_relaxed);
            frame_upload_lod_.store(result.metrics.blocksPerTexel, std::memory_order_relaxed);
        }
        const auto& camera = frame.camera;
        render_state_->publish(camera.center.x(), camera.center.y(), camera.pixelsPerChunk, camera.dimension);
    }
    return node;
}

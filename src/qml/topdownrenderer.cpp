#include "topdownrenderer.h"

#include <rhi/qrhi.h>

#include <QElapsedTimer>
#include <QQuickWindow>
#include <QSGGeometry>
#include <QSGNode>
#include <QSet>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "loguru/loguru.hpp"

// The shader wraps signed page coordinates with the same mask.
static constexpr int gridSide = 256;
static_assert(std::has_single_bit(unsigned(gridSide)));

static bool inWindow(const QRect& window, const TerrainWorldTileKey& key) {
    return window.intersects(QRect(key.x * key.lod, key.z * key.lod, key.lod, key.lod));
}

void ArrayTilePool::setPage(const TerrainWorldTileKey& key, std::optional<int> mapping) {
    if (!inWindow(pageTableWindow, key)) return;
    const int lod = std::countr_zero(unsigned(key.lod));
    const int x = key.x & (gridSide - 1);
    const int z = key.z & (gridSide - 1);
    uchar* entry = pageTableImages[lod].scanLine(z) + 4 * x;
    if (!mapping) {
        std::memset(entry, 0, 4);
    } else {
        const int layer = *mapping;
        // Keep the 14-bit coordinate tag in sync with regionHash in terrain_common.glsl.
        uint32_t hash = static_cast<uint16_t>(key.x) * 40503u;
        hash ^= static_cast<uint16_t>(key.z) * 60307u;
        hash = std::max(1u, (hash ^ (hash >> 8)) & 0x3FFFu);
        entry[0] = static_cast<uchar>(layer & 0xFF);
        entry[1] = static_cast<uchar>((layer >> 8) & 0xFF);
        entry[2] = static_cast<uchar>(0x80u | (layer < 0 ? 0x40u : 0u) | (hash >> 8));
        entry[3] = static_cast<uchar>(hash);
    }
    const int quadrant = (x >= gridSide / 2) + 2 * (z >= gridSide / 2);
    dirtyPages[lod][quadrant] |= QRect(x, z, 1, 1);
}

void ArrayTilePool::clearPage(const TerrainWorldTileKey& key) { setPage(key, std::nullopt); }

void ArrayTilePool::moveWindow(const QRect& window) {
    if (resetPages) {
        for (auto& image : pageTableImages) image.fill(0);
    }
    if (window == pageTableWindow) return;
    // Clear departing entries before writing aliases that wrap to the same slot.
    const QRect previous = pageTableWindow;
    tileLayers.removeIf([&](auto it) {
        if (inWindow(window, it.key())) return false;
        clearPage(it.key());
        return it.value() < 0;
    });
    pageTableWindow = window;
    for (auto it = tileLayers.cbegin(); it != tileLayers.cend(); ++it) {
        if (!inWindow(window, it.key())) continue;
        // A very wide view can alias fine fallback tiles. Restore overlapping
        // entries too when a departing alias may have cleared their slot.
        const int span = gridSide * it.key().lod;
        if (previous.width() > span || previous.height() > span || !inWindow(previous, it.key())) setPage(it.key(), it.value());
        if (it.value() >= 0) layerLastUsed[it.value()] = frameCounter;
    }
}

void ArrayTilePool::uploadPages(TerrainAtlasTexture& texture) {
    QVector<TerrainAtlasUpload> uploads;
    for (int lod = 0; lod < terrain_render_config::page_table_levels; ++lod) {
        const auto& image = pageTableImages[lod];
        if (resetPages) {
            uploads.append({image.copy(), {}, lod});
        } else {
            for (const auto& rect : dirtyPages[lod])
                if (!rect.isEmpty()) uploads.append({image.copy(rect), rect.topLeft(), lod});
        }
    }
    dirtyPages = {};
    resetPages = false;
    if (!uploads.isEmpty()) texture.queueUploads(std::move(uploads));
}

void ArrayTilePool::invalidate(const QRegion& stale, QVector<TerrainAtlasUpload>& colors, QVector<TerrainAtlasUpload>& surfaces) {
    // Include off-screen fallback levels. All incoming rectangles are aligned
    // to canonical regions in chunk space, including at negative coordinates.
    tileLayers.removeIf([&](auto it) {
        const auto& key = it.key();
        const int span = constant::RW * key.lod;
        const QRect group(key.x * span, key.z * span, span, span);
        if (!stale.intersects(group)) return false;
        const auto changed = stale.intersected(group);
        if (it.value() < 0 || changed == QRegion(group)) {
            if (it.value() >= 0) {
                retiringLayers.insert(it.value(), frameCounter);
            }
            clearPage(key);
            return true;
        }
        // Zero just the stale sub-rectangles, before any replacement writes.
        for (const QRect& rect : changed) {
            const QPoint offset = (rect.topLeft() - group.topLeft()) * 16 / key.lod;
            QImage clear(rect.width() * 16 / key.lod, rect.height() * 16 / key.lod, QImage::Format_RGBA8888);
            clear.fill(0);
            colors.append({clear, offset, it.value()});
            surfaces.append({clear, offset, it.value()});
        }
        return false;
    });
}

bool TopDownRenderer::createTerrainTextures(QRhi* rhi, QSGNode* root, int layers, TerrainArrayMaterial::Lighting lighting) {
    constexpr int pixels = terrain_render_config::region_blocks;
    auto allocate = [&](QSize size, int count) -> std::unique_ptr<TerrainAtlasTexture> {
        auto texture = std::make_unique<TerrainAtlasTexture>(size, count);
        texture->setFiltering(QSGTexture::Nearest);
        return texture->create(rhi) ? std::move(texture) : nullptr;
    };
    auto pageTable = allocate({gridSide, gridSide}, terrain_render_config::page_table_levels);
    if (!pageTable) return false;
    if (array_gpu_.biomePalette.isNull()) array_gpu_.biomePalette = TerrainTiles::biomePaletteImage();
    auto palette = std::make_unique<TerrainAtlasTexture>(array_gpu_.biomePalette);
    palette->setFiltering(QSGTexture::Nearest);
    if (!palette->create(rhi)) return false;

    // Allocate the whole set before publishing any residency. Back off on
    // devices where a supported array size still exceeds available memory.
    for (; layers >= 4; layers = layers == 4 ? 0 : std::max(4, layers / 2)) {
        auto color = allocate({pixels, pixels}, layers);
        if (!color) continue;
        auto surface = allocate({pixels, pixels}, layers);
        if (!surface) continue;
        // A valid sampler binding is required even when the index is disabled.
        auto overview = allocate({1, 1}, 1);
        if (!overview) continue;

        array_tile_pool_.geometrySize = {};
        array_tile_pool_.layerCount = layers;
        for (auto& image : array_tile_pool_.pageTableImages) image = QImage(gridSide, gridSide, QImage::Format_RGBA8888);
        array_gpu_.color = color.release();
        array_gpu_.surface = surface.release();
        array_gpu_.pageTable = pageTable.release();
        array_gpu_.overview = overview.release();
        array_gpu_.material = new TerrainArrayMaterial(array_gpu_.color, array_gpu_.surface, array_gpu_.pageTable, array_gpu_.overview,
                                                       palette.release(), lighting);
        array_gpu_.node = new QSGGeometryNode;
        auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4);
        geometry->setDrawingMode(QSGGeometry::DrawTriangleStrip);
        geometry->setVertexDataPattern(QSGGeometry::StaticPattern);
        array_gpu_.node->setGeometry(geometry);
        array_gpu_.node->setFlag(QSGNode::OwnsGeometry, true);
        array_gpu_.node->setMaterial(array_gpu_.material);
        array_gpu_.node->setFlag(QSGNode::OwnsMaterial, true);
        root->appendChildNode(array_gpu_.node);
        return true;
    }
    return false;
}

QSGNode* TopDownRenderer::render(QSGNode* oldNode, const TerrainFrameState& frame, TopDownResult& result) {
    constexpr int tilePixels = terrain_render_config::region_blocks;
    const auto& camera = frame.camera;
    const auto& settings = frame.settings;
    const bool overviewOnly = frame.request.overview;
    const bool transparentVoid = frame.transparentVoid;
    const int nextBlocksPerTexel = overviewOnly ? terrain_render_config::overview_blocks_per_texel : frame.request.blocksPerTexel;
    auto* root = oldNode ? oldNode : new QSGNode;
    auto* currentWindow = frame.window;
    auto* rhi = currentWindow
                    ? static_cast<QRhi*>(currentWindow->rendererInterface()->getResource(currentWindow, QSGRendererInterface::RhiResource))
                    : nullptr;
    const quint64 generation = frame.generation;
    const bool rebound = generation != applied_render_reset_generation_;
    const bool lost = !oldNode && array_gpu_.color && !rebound;
    if (rebound || !oldNode) {
        applied_render_reset_generation_ = generation;
        if (oldNode && array_gpu_.node) {
            root->removeChildNode(array_gpu_.node);
            delete array_gpu_.node;
        }
        // On scene graph loss Qt has already destroyed all node-owned resources.
        array_gpu_.resetPointers();
        allocation_failed_ = false;
        allocation_limit_ = 0;
    }
    result.redeliver = lost;
    if (!rhi || camera.pixelsPerChunk <= 0 || frame.size.width() <= 0 || frame.size.height() <= 0) return root;

    const int requested = settings.tileLayers();
    const int limit = std::min(requested, rhi->resourceLimit(QRhi::TextureArraySizeMax));
    if (allocation_limit_ != limit && array_gpu_.node) {
        root->removeChildNode(array_gpu_.node);
        delete array_gpu_.node;
        array_gpu_.resetPointers();
    }
    if (!array_gpu_.color) {
        if (allocation_failed_ && allocation_limit_ == limit) return root;
        const bool resized = allocation_limit_ > 0;
        allocation_limit_ = limit;
        const TerrainArrayMaterial::Lighting lighting{.ao = settings.gpu.ao_strength > 0.0f,
                                                      .shadows = settings.cpuShadowLevel > 0 && shadowReachBlocks(settings.gpu) > 0};
        allocation_failed_ = !createTerrainTextures(rhi, root, limit, lighting);
        if (allocation_failed_) {
            LOG_F(ERROR, "Unable to allocate terrain textures, layer limit %d", limit);
            return root;
        }
        result.createdLayers = array_tile_pool_.layerCount;
        result.redeliver |= resized;
    }
    const auto& collector = frame.timings;
    for (auto* texture : {array_gpu_.color, array_gpu_.surface, array_gpu_.pageTable, array_gpu_.overview}) {
        texture->setTimings(collector);
    }
    auto& pool = array_tile_pool_;
    const int layerCount = pool.layerCount;
    QRegion stale;
    bool reset = false;
    auto& readyTiles = frame.delivery;
    readyTiles.beginSync(camera.dimension, stale, reset);
    if (reset || result.createdLayers || camera.dimension != pool.activeDimension || camera.layer != pool.activeLayer) {
        pool.resetForViewChange(camera.dimension, camera.layer);
        stale = {};
    }

    ++pool.frameCounter;
    for (auto it = pool.retiringLayers.begin(); it != pool.retiringLayers.end();) {
        if (pool.frameCounter >= it.value() + 2) {
            pool.freeLayers.push_back(it.key());
            it = pool.retiringLayers.erase(it);
        } else {
            ++it;
        }
    }

    const auto overview = frame.delivery.overviewSnapshot();
    auto* overviewTexture = array_gpu_.overview;
    if (!overviewOnly || overview.image.isNull() || overview.dimension != camera.dimension) {
        pool.resetOverview();
        if (overviewTexture->textureSize().width() > 1 && overviewTexture->resizeOverview(rhi, 1))
            array_gpu_.node->markDirty(QSGNode::DirtyMaterial);
    } else if (overview.image.cacheKey() != pool.overviewCacheKey) {
        int side = std::min(overview.image.width(), rhi->resourceLimit(QRhi::TextureSizeMax));
        if (overviewTexture->textureSize().width() > 1) side = overviewTexture->textureSize().width();
        while (side >= 256 && !overviewTexture->resizeOverview(rhi, side)) side /= 2;
        pool.overviewCacheKey = overview.image.cacheKey();
        if (side >= 256) {
            const QImage image = overview.image.width() == side ? overview.image : overview.image.scaled(side, side);
            overviewTexture->queueUploads({TerrainAtlasUpload{image, QPoint(0, 0), 0}});
            pool.overviewChunks = overview.chunks;
        } else {
            pool.overviewChunks = {};
            LOG_F(WARNING, "Could not allocate the index overview");
        }
    }
    const qreal pxPerBlock = std::max<qreal>(0.0001, camera.pixelsPerChunk / 16.0);
    const qreal spanX = frame.size.width() / pxPerBlock;
    const qreal spanZ = frame.size.height() / pxPerBlock;
    const qreal worldX = camera.center.x() * 16.0 - spanX / 2.0;
    const qreal worldZ = camera.center.y() * 16.0 - spanZ / 2.0;
    const int tileWorld = terrain_render_config::region_blocks;
    const QRect visible(QPoint(terrainFloorDiv(static_cast<int>(std::floor(worldX)), tileWorld),
                               terrainFloorDiv(static_cast<int>(std::floor(worldZ)), tileWorld)),
                        QPoint(terrainFloorDiv(static_cast<int>(std::ceil(worldX + spanX)), tileWorld),
                               terrainFloorDiv(static_cast<int>(std::ceil(worldZ + spanZ)), tileWorld)));
    pool.moveWindow(visible.adjusted(-2, -2, 2, 2));
    readyTiles.prioritize(visible);

    // Budget paired color/surface writes. Invalidation clears are mandatory
    // before the page table can expose any changed region.
#ifdef Q_OS_ANDROID
    constexpr qint64 byteBudget = 2 * 1024 * 1024;
    constexpr int commandBudget = 128;
#else
    constexpr qint64 byteBudget = 8 * 1024 * 1024;
    constexpr int commandBudget = 384;
#endif
    constexpr qint64 preparationBudgetNs = 2'000'000;
    QElapsedTimer uploadClock;
    uploadClock.start();
    QVector<TerrainAtlasUpload> tileUploads;
    QVector<TerrainAtlasUpload> surfaceUploads;
    if (!stale.isEmpty()) pool.invalidate(stale, tileUploads, surfaceUploads);
    qint64 uploadBytes = 0;
    for (const auto& clear : std::as_const(tileUploads)) uploadBytes += 2 * clear.image.sizeInBytes();
    QHash<int, qsizetype> freshSlices;
    size_t deferred = 0;
    QSet<TerrainWorldTileKey> waitingGroups;
    QImage emptyPiece;
    int uploadedTileCount = 0;
    bool uploadedTerrain = false;
    bool layersExhausted = false;
    // Build at most one heap per sync, only when all free slices are used.
    // New assignments are pinned by the current request and never enter it.
    struct Candidate {
        TerrainWorldTileKey key;
        quint64 lastUsed;
    };
    QVector<Candidate> candidates;
    bool collected = false;
    const auto newer = [](const Candidate& a, const Candidate& b) { return a.lastUsed > b.lastUsed; };
    const auto takeLayer = [&]() -> int {
        if (!pool.freeLayers.isEmpty()) return pool.freeLayers.takeLast();
        // A pending retirement already covers one waiting group.
        if (pool.retiringLayers.size() > waitingGroups.size()) return -1;
        if (!collected) {
            for (auto it = pool.tileLayers.cbegin(); it != pool.tileLayers.cend(); ++it) {
                if (it.value() < 0) continue;
                if (it.key().lod == nextBlocksPerTexel && inWindow(frame.request.regions, it.key())) continue;
                candidates.append({it.key(), pool.layerLastUsed[it.value()]});
            }
            std::make_heap(candidates.begin(), candidates.end(), newer);
            collected = true;
        }
        if (candidates.isEmpty()) {
            layersExhausted = true;
            return -1;
        }
        std::pop_heap(candidates.begin(), candidates.end(), newer);
        const auto victim = candidates.takeLast().key;
        pool.clearPage(victim);
        pool.retiringLayers.insert(pool.tileLayers.take(victim), pool.frameCounter);
        return -1;
    };
    int visited = 0;
    while (readyTiles.size() > deferred) {
        if (visited++ &&
            (tileUploads.size() * 2 >= commandBudget || uploadBytes >= byteBudget || uploadClock.nsecsElapsed() >= preparationBudgetNs))
            break;
        const auto& front = readyTiles.front();
        Q_ASSERT(!overviewOnly && front.key.dimension == camera.dimension && front.key.layer == camera.layer &&
                 front.key.lod == nextBlocksPerTexel && frame.request.regions.contains(front.regionIndex()));
        // A fresh packed slice has already reserved the whole paired upload.
        const int resident = pool.tileLayers.value(front.key, -1);
        const int side = tilePixels / front.key.lod;
        qint64 bytes = 0;
        if (resident < 0) {
            if (!front.empty) bytes = 8 * tilePixels * tilePixels;
        } else if (!freshSlices.contains(resident) && !(front.empty && front.key.lod == 1)) {
            bytes = 8 * side * side;
        }
        if (uploadBytes && uploadBytes + bytes > byteBudget) break;
        int layer = resident;
        if (resident < 0 && !front.empty) {
            // Defer just the key. Its images remain shared until a layer is free.
            layer = waitingGroups.contains(front.key) ? -1 : takeLayer();
            if (layer < 0) {
                waitingGroups.insert(front.key);
                readyTiles.defer();
                ++deferred;
                continue;
            }
        }
        auto tile = readyTiles.pop();
        if (tile.empty && tile.key.lod > 1) {
            if (resident < 0 || freshSlices.contains(resident)) continue;
            if (emptyPiece.isNull()) {
                emptyPiece = QImage(side, side, QImage::Format_RGBA8888);
                emptyPiece.fill(0);
            }
            tile.color = tile.surface = emptyPiece;
        }
        if (tile.empty && tile.key.lod == 1) {
            if (resident >= 0) pool.retiringLayers.insert(resident, pool.frameCounter);
            if (inWindow(pool.pageTableWindow, tile.key)) {
                pool.tileLayers.insert(tile.key, -1);
                pool.setPage(tile.key, -1);
            } else {
                pool.tileLayers.remove(tile.key);
            }
            continue;
        }
        if (resident < 0) {
            pool.tileLayers.insert(tile.key, layer);
            pool.setPage(tile.key, layer);
            if (tile.key.lod > 1) {
                // Fold all pieces for a new slice into its zeroed backing
                // images. No stale pixels and only two uploads for the group.
                const auto blank = [] {
                    QImage image(tilePixels, tilePixels, QImage::Format_RGBA8888);
                    image.fill(0);
                    return image;
                };
                freshSlices.insert(layer, tileUploads.size());
                tileUploads.append({blank(), {}, layer});
                surfaceUploads.append({blank(), {}, layer});
            }
        }
        pool.layerLastUsed[layer] = pool.frameCounter;
        ++uploadedTileCount;
        uploadedTerrain |= !tile.empty;
        uploadBytes += bytes;
        const auto fresh = freshSlices.constFind(layer);
        if (fresh != freshSlices.cend()) {
            const auto paste = [&](QImage& target, const QImage& source) {
                const auto offset = tile.destination;
                for (int row = 0; row < source.height(); ++row)
                    std::memcpy(target.scanLine(offset.y() + row) + 4 * offset.x(), source.constScanLine(row), 4 * source.width());
            };
            paste(tileUploads[*fresh].image, tile.color);
            paste(surfaceUploads[*fresh].image, tile.surface);
        } else {
            tileUploads.append({std::move(tile.color), tile.destination, layer});
            surfaceUploads.append({std::move(tile.surface), tile.destination, layer});
        }
    }
    const auto waiting = readyTiles.size();
    if (waiting > 0) {
        const bool budgetYield = waiting > deferred;
        // With every layer pinned by the visible window, retrying each frame
        // cannot free one; wait for a camera or retirement change instead.
        if (budgetYield || !layersExhausted || !pool.retiringLayers.isEmpty()) {
            result.repaint = true;
        } else if (!pool.layersExhaustedLogged) {
            LOG_F(WARNING, "Terrain tile array exhausted: %d layers are all visible at %d blocks per texel", layerCount,
                  nextBlocksPerTexel);
            pool.layersExhaustedLogged = true;
        }
    } else {
        pool.layersExhaustedLogged = false;
    }
    const int uploadCommands = static_cast<int>(tileUploads.size() + surfaceUploads.size());
    const double uploadPrepMs = uploadClock.nsecsElapsed() / 1.0e6;
    if (!tileUploads.isEmpty()) array_gpu_.color->queueUploads(std::move(tileUploads));
    if (!surfaceUploads.isEmpty()) array_gpu_.surface->queueUploads(std::move(surfaceUploads));

    pool.uploadPages(*array_gpu_.pageTable);

    if (!pool.geometrySize.isValid() || pool.geometrySize != frame.size) {
        auto* vertices = static_cast<QSGGeometry::TexturedPoint2D*>(array_gpu_.node->geometry()->vertexData());
        vertices[0].set(0.0f, 0.0f, 0.0f, 0.0f);
        vertices[1].set(static_cast<float>(frame.size.width()), 0.0f, 1.0f, 0.0f);
        vertices[2].set(0.0f, static_cast<float>(frame.size.height()), 0.0f, 1.0f);
        vertices[3].set(static_cast<float>(frame.size.width()), static_cast<float>(frame.size.height()), 1.0f, 1.0f);
        array_gpu_.node->geometry()->markVertexDataDirty();
        array_gpu_.node->markDirty(QSGNode::DirtyGeometry);
        pool.geometrySize = frame.size;
    }
    const qreal devicePxPerBlock = pxPerBlock * currentWindow->effectiveDevicePixelRatio();
    TerrainArrayUniformBody body;
    body.void_options[0] = transparentVoid ? 1.0f : 0.0f;
    {
        constexpr qreal outline_device_pixels = 4.0;
        constexpr qreal outline_min_device_pixels_per_block = 0.125;
        if (frame.outline && !overviewOnly && devicePxPerBlock >= outline_min_device_pixels_per_block) {
            body.void_options[1] = static_cast<float>(outline_device_pixels / devicePxPerBlock);
            body.void_options[2] = static_cast<float>(1.0 / devicePxPerBlock);
        }
    }
    body.checker = {float(frame.checker.redF()), float(frame.checker.greenF()), float(frame.checker.blueF()), 1.0f};
    body.checker_alternate = {float(frame.alternate.redF()), float(frame.alternate.greenF()), float(frame.alternate.blueF()), 1.0f};
    body.view = {static_cast<float>(worldX), static_cast<float>(worldZ), static_cast<float>(spanX), static_cast<float>(spanZ)};
    const int lodIndex = std::countr_zero(static_cast<unsigned>(nextBlocksPerTexel));
    body.params = {static_cast<float>(tileWorld), static_cast<float>(gridSide), static_cast<float>(lodIndex),
                   static_cast<float>(nextBlocksPerTexel)};
    body.tint[3] = overviewOnly ? 1.0f : 0.0f;
    body.overview = {float(pool.overviewChunks.x() * 16), float(pool.overviewChunks.y() * 16), float(pool.overviewChunks.width() * 16),
                     float(pool.overviewChunks.height() * 16)};
    {
        const auto& gpu = settings.gpu;
        int sunX = -1;
        int sunZ = -1;
        gpuSunStep(sunX, sunZ);
        const int shadowReach = shadowReachBlocks(gpu);
        const qreal texelPixels = devicePxPerBlock * nextBlocksPerTexel;
        const float baseEdgeWidth = static_cast<float>(std::clamp<qreal>(1.0 / std::max<qreal>(texelPixels, 0.01), 0.25, 0.5));
        body.shade = {static_cast<float>(sunX), static_cast<float>(sunZ), static_cast<float>(shadowReach), gpu.shadow_step};
        body.shadow = {static_cast<float>(1.0 - std::clamp(settings.cpuShadowLevel, 0, 255) / 255.0 * 0.75), gpu.shadow_strength,
                       std::clamp(baseEdgeWidth * gpu.bevel_width, 0.0625f, 0.75f), gpu.biome_blend_blocks};
        // Keep the light transition independent of the device's texture budget.
        body.ao = {gpu.ao_strength, static_cast<float>(camera.pixelsPerChunk), gpu.ao_radius, static_cast<float>(gpu.ao_steps)};
        body.tint = {gpu.saturation, gpu.brightness, gpu.bevel_strength, overviewOnly ? 1.0f : 0.0f};
        body.water = {gpu.water_base_color[0], gpu.water_base_color[1], gpu.water_base_color[2],
                      gpu.shadow_gaps && camera.layer == MapRenderOptions::Terrain ? 1.0f : 0.0f};
        body.material = {gpu.grass_height_base, gpu.grass_height_range, gpu.grass_height_enabled ? 1.0f : 0.0f,
                         camera.layer == MapRenderOptions::Terrain ? 1.0f : 0.0f};
        body.grass_color = {gpu.grass_height_color[0], gpu.grass_height_color[1], gpu.grass_height_color[2], 0.0f};
    }
    if (std::memcmp(&array_gpu_.material->uniforms(), &body, sizeof(body)) != 0) {
        array_gpu_.material->setUniforms(body);
        array_gpu_.node->markDirty(QSGNode::DirtyMaterial);
    }
    if (array_gpu_.color->hasPendingUploads() || array_gpu_.surface->hasPendingUploads() || array_gpu_.pageTable->hasPendingUploads() ||
        array_gpu_.overview->hasPendingUploads()) {
        array_gpu_.node->markDirty(QSGNode::DirtyMaterial);
        result.repaint = true;
    }
    if (frame.timings) {
        if (!overviewOnly) frame.timings->syncRefill(uploadedTerrain, waiting == 0);
        auto& metrics = result.metrics;
        metrics.blocksPerTexel = nextBlocksPerTexel;
        metrics.atlasSlotsPerSide = gridSide;
        metrics.uploadedTiles = uploadedTileCount;
        metrics.uploadCommands = uploadCommands;
        metrics.uploadBytes = uploadBytes;
        metrics.uploadPrepMs = uploadPrepMs;
        // Residency is reset on every dimension or layer change, so every key
        // belongs to the active view.
        for (auto it = pool.tileLayers.cbegin(); it != pool.tileLayers.cend(); ++it) {
            if (it.value() >= 0)
                ++metrics.terrainSlots;
            else
                ++metrics.emptySlots;
        }
        metrics.loadingSlots = static_cast<int>(waiting);
    }
    result.rendered = true;
    return root;
}

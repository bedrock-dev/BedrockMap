#include "model/mapviewstate.h"

#include <algorithm>
#include <cmath>

#include "base/config.h"
#include "render/oblique.h"

MapViewState::MapViewState(const setting::Settings& settings, QObject* parent) : QObject(parent), settings_(settings) {
    world_to_view_.scale(DEFAULT_SCALE, DEFAULT_SCALE);
}

void MapViewState::applyConfiguredZoomLimits(bool chunk_index_available) {
    if (obliqueView()) {
        applyTerrainZoomLimits(chunk_index_available);
        return;
    }
    const qreal minimum =
        chunk_index_available ? static_cast<qreal>(constant::MINIMUM_ZOOM_SCALE) : static_cast<qreal>(settings_.minimumScaleLevel);
    const qreal maximum = static_cast<qreal>(settings_.maximumScaleLevel);
    // setScale() clamps through std::clamp, which requires lo <= hi. An inverted
    // pair would otherwise pin the scale to one end and make zooming one-way.
    setMinScale(std::min(minimum, maximum));
    setMaxScale(std::max(minimum, maximum));
}

void MapViewState::setViewportSize(const QSize& size) {
    // The margin keeps a ring of terrain around the viewport so panning reveals
    // already-rendered pixels instead of a gap.
    constexpr int MARGIN = 10;
    if (viewport_size_ == size) return;  // idempotent: callers may re-assert the size
    viewport_size_ = size;
    const QRect camera(-MARGIN, -MARGIN, size.width() + 2 * MARGIN, size.height() + 2 * MARGIN);
    camera_ = camera;
    emit viewChanged();
}

void MapViewState::applyTerrainZoomLimits(bool overview_available, int available_layers) {
    qreal minimum = overview_available ? constant::MINIMUM_ZOOM_SCALE : constant::MINIMUM_TERRAIN_SCALE;
    if (obliqueView()) {
        // Limit the footprint of full-resolution projected regions without
        // changing projection when the wheel or a pinch reaches the limit.
        minimum = std::max(18.0, (viewport_size_.width() + 2.0 * viewport_size_.height()) / 192.0);
    } else if (!overview_available && available_layers >= 4 && !viewport_size_.isEmpty()) {
        // At the last detailed level, reserve a partial slice per axis for
        // arbitrary alignment and four chunks per edge for lighting and rounding.
        constexpr int chunksPerSlice = constant::RW * constant::MAX_TERRAIN_BLOCKS_PER_TEXEL;
        const auto slices = [&](int pixels) { return std::ceil((pixels / minimum + 8.0) / chunksPerSlice) + 1; };
        while (slices(viewport_size_.width()) * slices(viewport_size_.height()) > available_layers) minimum *= 1.25;
    }
    setMinScale(minimum);
    setMaxScale(std::max(minimum, qreal(settings_.maximumScaleLevel)));
    if (scale() < minScale() || scale() > maxScale())
        setScale(scale(), QPointF(viewport_size_.width() / 2.0, viewport_size_.height() / 2.0));
}

QSize MapViewState::viewportSize() const { return viewport_size_; }

void MapViewState::setScale(qreal scale, const QPointF& anchorViewPos) {
    if (!std::isfinite(scale) || scale <= 0.0) return;
    scale = std::clamp(scale, min_scale_, max_scale_);

    // A non-finite anchor would poison the transform permanently: every later
    // scale() read would be NaN and zooming could never recover. Fall back to the
    // viewport centre instead.
    QPointF anchor = anchorViewPos;
    if (!std::isfinite(anchor.x()) || !std::isfinite(anchor.y()))
        anchor = QPointF(viewport_size_.width() / 2.0, viewport_size_.height() / 2.0);

    // Keep the world point under the anchor pinned while the scale changes.
    const QPointF center(viewport_size_.width() * 0.5, viewport_size_.height() * 0.5);
    anchor = center + mapDragDelta(anchor - center);
    const QPointF world = world_to_view_.inverted().map(anchor);
    world_to_view_ = QTransform();
    world_to_view_.translate(anchor.x(), anchor.y());
    world_to_view_.scale(scale, scale);
    world_to_view_.translate(-world.x(), -world.y());
    emit viewChanged();
}

void MapViewState::zoomBy(qreal factor, const QPointF& anchorViewPos) {
    if (factor <= 0.0) return;
    setScale(scale() * factor, anchorViewPos);
}

void MapViewState::zoomToAdjacentLevel(int direction, const QPointF& anchorViewPos) {
    if (direction == 0) return;

    const qreal current = scale();
    if (!std::isfinite(current) || current <= 0.0) return;

    const qreal octave = std::exp2(std::floor(std::log2(current)));
    constexpr qreal EPSILON = 1.0e-6;
    qreal target = current;

    if (direction > 0) {
        const qreal step = octave / ZOOM_SUBDIVISIONS_PER_OCTAVE;
        target = (std::floor(current / step + EPSILON) + 1.0) * step;
    } else if (std::abs(current - octave) <= octave * EPSILON) {
        // At an exact power of two, the preceding level belongs to the octave
        // below (e.g. 2 -> 1.75 rather than 1.5).
        const qreal previous_octave = octave * 0.5;
        target = previous_octave * (1.0 + static_cast<qreal>(ZOOM_SUBDIVISIONS_PER_OCTAVE - 1) / ZOOM_SUBDIVISIONS_PER_OCTAVE);
    } else {
        const qreal step = octave / ZOOM_SUBDIVISIONS_PER_OCTAVE;
        target = (std::ceil(current / step - EPSILON) - 1.0) * step;
    }

    setScale(target, anchorViewPos);
}

void MapViewState::translate(const QPointF& delta, bool notify) {
    world_to_view_.translate(delta.x(), delta.y());
    if (notify) emit viewChanged();
}

void MapViewState::setDim(int dim) {
    if (options_.dim == dim) return;
    options_.setDim(dim);
    emit dimChanged(dim);
    emit viewChanged();
}

void MapViewState::setLayer(MapRenderOptions::LayerType layer) {
    if (options_.layer == layer) return;
    options_.setLayer(layer);
    emit viewChanged();
}

void MapViewState::setOther(MapRenderOptions::OtherType other, bool value) {
    if (options_.getOther(other) == value) return;
    options_.setOther(other, value);
    emit viewChanged();
}

std::tuple<bl::chunk_pos, bl::chunk_pos, QRect> MapViewState::renderRange() const { return renderRange(camera_); }

std::tuple<bl::chunk_pos, bl::chunk_pos, QRect> MapViewState::renderRange(const QRect& viewRect) const {
    const QTransform view_to_world = world_to_view_.inverted();
    const QPointF top_left = view_to_world.map(QPointF(viewRect.x(), viewRect.y()));
    const QPointF bottom_right = view_to_world.map(QPointF(viewRect.x() + viewRect.width(), viewRect.y() + viewRect.height()));
    const bl::chunk_pos min_chunk(static_cast<int>(std::floor(top_left.x())) - 1, static_cast<int>(std::floor(top_left.y())) - 1,
                                  options_.dim);
    const bl::chunk_pos max_chunk(static_cast<int>(std::floor(bottom_right.x())), static_cast<int>(std::floor(bottom_right.y())),
                                  options_.dim);
    return {min_chunk, max_chunk, viewRect};
}

QPointF MapViewState::chunkPosToViewPos(const bl::chunk_pos& cp) const {
    return world_to_view_.map(QPointF(static_cast<qreal>(cp.x), static_cast<qreal>(cp.z)));
}

QPointF MapViewState::blockPosToViewPos(const bl::block_pos& bp) const {
    return world_to_view_.map(QPointF(static_cast<qreal>(bp.x) / 16.0, static_cast<qreal>(bp.z) / 16.0));
}

bl::chunk_pos MapViewState::viewPosToChunkPos(const QPointF& vp) const {
    const QPointF world = world_to_view_.inverted().map(vp);
    return bl::chunk_pos(static_cast<int>(std::floor(world.x())), static_cast<int>(std::floor(world.y())), options_.dim);
}

QPoint MapViewState::viewPosToBlockPos(const QPointF& vp) const {
    const QPointF world = world_to_view_.inverted().map(vp);
    return QPoint(static_cast<int>(std::floor(world.x() * 16.0)), static_cast<int>(std::floor(world.y() * 16.0)));
}

bl::chunk_pos MapViewState::chunkPosAt(const QPointF& view_pos, const QSize& viewport) const {
    const QPointF world = transformForViewport(viewport).inverted().map(view_pos);
    return bl::chunk_pos(static_cast<int>(std::floor(world.x())), static_cast<int>(std::floor(world.y())), options_.dim);
}

QPoint MapViewState::blockPosAt(const QPointF& view_pos, const QSize& viewport) const {
    const QPointF world = transformForViewport(viewport).inverted().map(view_pos);
    return QPoint(static_cast<int>(std::floor(world.x() * 16.0)), static_cast<int>(std::floor(world.y() * 16.0)));
}

QPointF MapViewState::centerWorldPos() const {
    const QSize size = viewportSize();
    return world_to_view_.inverted().map(QPointF(size.width() / 2.0, size.height() / 2.0));
}

bool MapViewState::obliqueView() const { return settings_.gpuOrthographicView; }

QPointF MapViewState::mapDragDelta(QPointF pixels) const { return obliqueView() ? oblique::inverse(pixels) : pixels; }

MapCameraState MapViewState::cameraState() const {
    return MapCameraState{centerWorldPos(), scaleLevel(), options_.dim, static_cast<int>(options_.layer), obliqueView()};
}

QTransform MapViewState::transformForViewport(const QSize& size) const {
    // Rebuild worldToView() for a different viewport size.
    const QPointF world_center = centerWorldPos();
    QTransform result;
    result.translate(size.width() / 2.0, size.height() / 2.0);
    result.scale(scale(), scale());
    result.translate(-world_center.x(), -world_center.y());
    return result;
}

void MapViewState::setOpenedChunk(const bl::chunk_pos& pos) {
    opened_chunk_ = pos;
    emit viewChanged();
}

void MapViewState::clearOpenedChunk() {
    opened_chunk_.reset();
    emit viewChanged();
}

void MapViewState::beginSelectionDrag(const bl::chunk_pos& pos) {
    selection_.startDrag(pos);
    emit viewChanged();
}

void MapViewState::updateSelectionDrag(const bl::chunk_pos& pos) {
    selection_.updateDrag(pos);
    emit viewChanged();
}

void MapViewState::finishSelectionDrag() {
    selection_.finishDrag();
    emit viewChanged();
    emit selectionChanged();
}

void MapViewState::cancelSelectionDrag() {
    selection_.cancelDrag();
    emit viewChanged();
    emit selectionChanged();
}

void MapViewState::clearSelection() {
    selection_.clear();
    emit viewChanged();
    emit selectionChanged();
}

void MapViewState::setSelectionRegion(const QRegion& region) {
    selection_.setRegion(region);
    emit viewChanged();
    emit selectionChanged();
}

void MapViewState::setSelectionMode(ChunkSelection::Mode mode) {
    if (selection_.mode() == mode) return;
    selection_.setMode(mode);
}

void MapViewState::setSelectionVisible(bool visible) {
    if (selection_visible_ == visible) return;
    selection_visible_ = visible;
    emit viewChanged();
}

#include "render/regionrenderscheduler.h"

#include <QMetaObject>
#include <algorithm>
#include <cstdint>

#include "loader/asynclevelloader.h"

RegionRenderScheduler::RegionRenderScheduler(AsyncLevelLoader* loader, QObject* parent)
    : QObject(parent), loader_(loader), owner_thread_(QThread::currentThread()) {
    qRegisterMetaType<RegionRenderResult>();
    pool_.setMaxThreadCount(loader_->settings().threadCount);
}

void RegionRenderScheduler::assertOwnerThread() const {
    Assert(QThread::currentThread() == owner_thread_, "RegionRenderScheduler", "scheduler state must be accessed from the owning thread");
}

bool RegionRenderScheduler::inViewport(const region_pos& pos) const {
    return viewport_valid_ && pos.dim == viewport_min_.dim && pos.x >= viewport_min_.x && pos.x <= viewport_max_.x &&
           pos.z >= viewport_min_.z && pos.z <= viewport_max_.z;
}

void RegionRenderScheduler::setViewport(const region_pos& minRegion, const region_pos& maxRegion) {
    assertOwnerThread();
    if (viewport_valid_ && viewport_min_ == minRegion && viewport_max_ == maxRegion) return;
    viewport_min_ = minRegion;
    viewport_max_ = maxRegion;
    viewport_valid_ = true;

    // Drop stale queued work; running LevelDB reads are allowed to finish.
    discardPendingOutsideViewport();
    rebuildQueue();
    dispatch();
}

void RegionRenderScheduler::request(const region_pos& pos, const MapFilter& filter, const TerrainTileRequest& tile_request) {
    assertOwnerThread();
    if (!accepting_.load(std::memory_order_acquire) || active_.count(pos) != 0) return;
    const auto version = ++next_version_;
    pending_.insert_or_assign(pos, PendingTask{pos, filter, tile_request, version});
    queue_.push(makeQueueEntry(pending_.at(pos)));
    maybeRebuildQueue();
    dispatch();
}

bool RegionRenderScheduler::contains(const region_pos& pos) const {
    assertOwnerThread();
    return active_.count(pos) != 0 || pending_.count(pos) != 0;
}

void RegionRenderScheduler::pause() {
    assertOwnerThread();
    accepting_.store(false, std::memory_order_release);
    reset();
}

void RegionRenderScheduler::invalidate(const region_pos& pos) {
    assertOwnerThread();
    pending_.erase(pos);
    // Retire only this bake. Its callback cannot erase a newer bake for the same region.
    active_.erase(pos);
}

void RegionRenderScheduler::resume() {
    assertOwnerThread();
    if (accepting_.exchange(true, std::memory_order_acq_rel)) return;
    dispatch();
}

void RegionRenderScheduler::reset() {
    assertOwnerThread();
    pool_.clear();
    pending_.clear();
    queue_ = {};
    active_.clear();
    dispatch();
}

RegionRenderScheduler::QueueEntry RegionRenderScheduler::makeQueueEntry(const PendingTask& task) const {
    const auto centerX = static_cast<int64_t>(viewport_min_.x) + (static_cast<int64_t>(viewport_max_.x) - viewport_min_.x) / 2;
    const auto centerZ = static_cast<int64_t>(viewport_min_.z) + (static_cast<int64_t>(viewport_max_.z) - viewport_min_.z) / 2;
    const auto dx = static_cast<int64_t>(task.pos.x) - centerX;
    const auto dz = static_cast<int64_t>(task.pos.z) - centerZ;
    return QueueEntry{task.pos, inViewport(task.pos), dx * dx + dz * dz, task.version};
}

void RegionRenderScheduler::maybeRebuildQueue() {
    // Compact stale heap entries so bookkeeping stays proportional to live work.
    constexpr std::size_t QUEUE_SLACK = 64;
    const auto pendingSize = pending_.size();
    const auto rebuildLimit = pendingSize * 2 + QUEUE_SLACK;
    if (queue_.size() > rebuildLimit) rebuildQueue();
}

void RegionRenderScheduler::discardPendingOutsideViewport() {
    if (!viewport_valid_) return;
    for (auto it = pending_.begin(); it != pending_.end();) {
        if (!inViewport(it->first)) {
            it = pending_.erase(it);
        } else {
            ++it;
        }
    }
}

void RegionRenderScheduler::rebuildQueue() {
    queue_ = {};
    for (const auto& [pos, task] : pending_) {
        (void)pos;
        queue_.push(makeQueueEntry(task));
    }
}

std::optional<RegionRenderScheduler::PendingTask> RegionRenderScheduler::takeBestPending() {
    for (;;) {
        while (!queue_.empty()) {
            const auto entry = queue_.top();
            queue_.pop();
            const auto it = pending_.find(entry.pos);
            if (it != pending_.end() && it->second.version == entry.version) return std::move(it->second);
        }

        // Rebuild as a fallback if all heap entries were invalidated.
        if (pending_.empty()) return std::nullopt;
        rebuildQueue();
    }
}

void RegionRenderScheduler::dispatch() {
    while (accepting_.load(std::memory_order_acquire) && active_.size() < static_cast<size_t>(pool_.maxThreadCount()) &&
           !pending_.empty()) {
        maybeRebuildQueue();
        auto next = takeBestPending();
        if (!next) return;
        const auto pos = next->pos;
        auto filter = std::move(next->filter);
        const auto tile_request = next->tile_request;
        pending_.erase(pos);
        const auto version = next->version;
        active_.emplace(pos, version);

        auto* task = new LoadRegionTask(loader_, pos, std::move(filter), tile_request);
        connect(
            task, &LoadRegionTask::finish, this, [this, version](RegionRenderResult result) { onTaskFinished(std::move(result), version); },
            Qt::QueuedConnection);
        pool_.start(task);
    }
}

void RegionRenderScheduler::onTaskFinished(RegionRenderResult result, quint64 version) {
    assertOwnerThread();
    const auto active = active_.find(result.pos);
    if (active == active_.end() || active->second != version) {
        dispatch();
        return;
    }
    active_.erase(active);
    if (!accepting_.load(std::memory_order_acquire)) return;
    if (result.region) result.region->revision = version;
    emit regionFinished(std::move(result));
    dispatch();
}

void RegionRenderScheduler::clear() {
    // Stop workers before clearing the UI-thread-owned scheduler maps.
    accepting_.store(false, std::memory_order_release);
    pool_.clear();
    pool_.waitForDone();
    if (QThread::currentThread() == owner_thread_) {
        pending_.clear();
        queue_ = {};
        active_.clear();
    } else {
        // Finish on the owning thread after queued worker completions are delivered.
        QMetaObject::invokeMethod(
            this,
            [this]() {
                pending_.clear();
                queue_ = {};
                active_.clear();
            },
            Qt::BlockingQueuedConnection);
    }
}

void RegionRenderScheduler::waitForDone() { pool_.waitForDone(); }

int RegionRenderScheduler::pendingCount() const {
    assertOwnerThread();
    return static_cast<int>(pending_.size());
}

int RegionRenderScheduler::activeCount() const {
    assertOwnerThread();
    return static_cast<int>(active_.size());
}

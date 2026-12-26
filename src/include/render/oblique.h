#pragma once

#include <QImage>
#include <QPointF>
#include <QRect>
#include <QSize>
#include <QTransform>
#include <cstdint>
#include <optional>
#include <vector>

namespace bl {
    class chunk;
    struct palette_entry;
}  // namespace bl
struct RenderStyle;
struct ChunkRegion;
struct MapFilter;

// A fixed southeast view. Projected pixels are (2*(x-z), x+z-2*(y-64)).
namespace oblique {
    inline constexpr double pixelScale = 0.3535533905932738;
    inline constexpr int referenceY = 64;
    inline constexpr int minY = -64;
    inline constexpr int maxY = 319;
    inline constexpr int shadowReach = 48;
    [[nodiscard]] float shadowStrength(const RenderStyle& style);

    // Scratch space for one 16-block-wide strip, discarded after baking.
    class SunStrip {
       public:
        explicit SunStrip(float strength) : strength_(strength) {}
        struct Shadow {
            float cap{}, left{};
        };
        void reset();
        void seed(bl::chunk& chunk, int rz, const MapFilter& filter, QRect clip = {0, 0, 16, 16});
        [[nodiscard]] Shadow sampleAndCast(int x, int y, int z, const bl::palette_entry& entry, bool visible);

       private:
        struct Ray {
            std::uint8_t solid{}, leaves{};
        };
        std::vector<Ray> rays_;
        float strength_;
    };

    inline QPointF project(QPointF p) { return {2 * (p.x() - p.y()), p.x() + p.y()}; }
    inline QPointF inverse(QPointF delta) {
        return {(.5 * delta.y() + .25 * delta.x()) / pixelScale, (.5 * delta.y() - .25 * delta.x()) / pixelScale};
    }

    // Map chunk coordinates on the reference plane to viewport pixels.
    inline QTransform planeTransform(QPointF center, QPointF midpoint, double pixelsPerChunk) {
        const auto x = project({1, 0}) * (pixelScale * pixelsPerChunk);
        const auto z = project({0, 1}) * (pixelScale * pixelsPerChunk);
        QTransform result(x.x(), x.y(), z.x(), z.y(), midpoint.x(), midpoint.y());
        result.translate(-center.x(), -center.y());
        return result;
    }

    // Screen coordinates expressed in block units at one pixel per block.
    struct Projection {
        int bottom, top, origin;
        [[nodiscard]] QRectF bounds(QRectF blocks) const;
        [[nodiscard]] QRectF sourceBounds(QRectF projected) const;
    };
    [[nodiscard]] Projection projection(const MapFilter& filter, bool caves);
    [[nodiscard]] QRect regionWindow(QPointF centerChunks, QSize viewport, double pixelsPerChunk);
    void drawChunk(QImage& image, const ChunkRegion& region, bl::chunk& chunk, int rx, int rz, SunStrip* sun, const MapFilter& filter,
                   const RenderStyle& style, QRect clip = {0, 0, 16, 16}, QImage* surface = nullptr);
    void crop(QImage& image, int originY, QImage* surface = nullptr);

    enum class Face { Top = 1, South, East };
    struct Hit {
        int x, y, z;
        Face face;
    };
    // Coordinates are relative to the cropped color image, in native projection pixels.
    [[nodiscard]] std::optional<Hit> pick(const QImage& surface, QPointF point);
}  // namespace oblique

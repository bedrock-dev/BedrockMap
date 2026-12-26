#include "render/oblique.h"

#include <QVector3D>
#include <algorithm>
#include <cmath>

#include "color.h"
#include "loader/mapfilter.h"
#include "palette.h"
#include "render/mapcontent.h"
#include "render/renderstyle.h"
#include "render/terraintiles.h"

namespace {
    constexpr int side = terrain_render_config::region_blocks;
    constexpr int width = side * 4;
    constexpr int height = 2 * (side + oblique::maxY - oblique::minY + 1);
    constexpr int stripLength = side + oblique::shadowReach;
    constexpr int raysPerColumn = oblique::maxY - oblique::minY + 1 + stripLength;
    static_assert(stripLength <= 255 && oblique::shadowReach % 16 == 0 && oblique::shadowReach <= side);

    // Visible faces, AO probes and off-tile casters must see the same voxels.
    struct FilteredChunk {
        bl::chunk& chunk;
        const MapFilter& filter;
        QRect clip;
        const bool checkBlocks = !filter.isBlockFilterDefault();
        const bool checkBiomes = !filter.biome_black_mode_ || !filter.biomes_list_.empty();
        const int bottom = std::max({oblique::minY, chunk.get_y_range().first, filter.enable_layer_ ? filter.layer : oblique::minY});
        const int top = std::min({oblique::maxY, chunk.get_y_range().second, filter.enable_layer_ ? filter.layer : oblique::maxY});

        const bl::palette_entry* at(int x, int y, int z) const {
            if (!clip.contains(x, z)) return nullptr;
            if (y < bottom || y > top) return nullptr;
            const auto* entry = chunk.get_block_entry(x, y, z);
            if (!entry || entry->is_air || entry->is_unknown) return nullptr;
            if (checkBlocks && filter.blocks_list_.contains(entry->name) == filter.block_black_mode_) return nullptr;
            if (checkBiomes && filter.biomes_list_.contains(chunk.get_biome(x, y, z)) == filter.biome_black_mode_) return nullptr;
            return entry;
        }
    };

    QRgb blockColor(const bl::palette_entry& entry, const BlockTipsInfo& info) {
        auto rgb = entry.base_color;
        if (entry.tint_kind != bl::biome_tint_kind::none) {
            const auto tint = bl::get_biome_tint_color(info.biome, entry.tint_kind);
            const auto apply = [](int c, int t) { return c * std::min(255, t * 13 / 10) / 255; };
            rgb.r = apply(rgb.r, tint.r);
            rgb.g = apply(rgb.g, tint.g);
            rgb.b = apply(rgb.b, tint.b);
        }
        if (entry.is_water) {
            const float depth = std::clamp((info.height - info.solid_height - 1) / 15.f, 0.f, 1.f);
            return qRgb(int(rgb.r * (1.f - .55f * depth)), int(rgb.g * (.98f - .42f * depth) + 20 * (1 - depth)),
                        std::min(235, int(rgb.b * (1.12f - .18f * depth) + 12)));
        }
        if (entry.tint_kind == bl::biome_tint_kind::grass || entry.tint_kind == bl::biome_tint_kind::leaves)
            return qRgb(rgb.r * 94 / 100, std::min(255, rgb.g * 108 / 100), rgb.b * 92 / 100);
        return qRgb(rgb.r, rgb.g, rgb.b);
    }

    // Mirror gradeColor in terrain_material.glsl before packing the baked face into RGBA8.
    QRgb shade(QRgb color, const QVector3D& light, float occlusion, const RenderStyle::Color& tone) {
        const float gain = (1.f - std::min(.58f, occlusion)) * tone.brightness / 255.f;
        float r = qRed(color) * light.x() * gain;
        float g = qGreen(color) * light.y() * gain;
        float b = qBlue(color) * light.z() * gain;
        const float luma = .2126f * r + .7152f * g + .0722f * b;
        const float t = std::min(luma, 1.f);
        const float contrast = 1.f + 2.f * (tone.contrast - 1.f) * (2.f * t - 1.f) * (1.f - t);
        const auto grade = [&](float c) { return std::max(0.f, luma + (c - luma) * tone.saturation) * contrast; };
        r = grade(r);
        g = grade(g);
        b = grade(b);
        constexpr float knee = .85f;
        const float peak = std::max({r, g, b});
        float scale = 255.f;
        if (peak > knee) {
            const float excess = peak - knee;
            scale *= (knee + (1.f - knee) * excess / (1.f - knee + excess)) / peak;
        }
        return qRgb(qRound(r * scale), qRound(g * scale), qRound(b * scale));
    }
}  // namespace

float oblique::shadowStrength(const RenderStyle& style) {
    return style.shadow.strength * std::clamp(style.shadow.level, 0, 255) * (.75f / 255.f);
}

void oblique::SunStrip::reset() { rays_.assign(16 * raysPerColumn, Ray{}); }

oblique::SunStrip::Shadow oblique::SunStrip::sampleAndCast(int x, int y, int z, const bl::palette_entry& entry, bool visible) {
    // The lit wall faces +Z. With a 45-degree sun, Y-Z stays constant
    // along a ray. A cube covers two such intervals, one per sunlit face.
    auto* cap = &rays_[x * raysPerColumn + y - minY + stripLength - z];
    auto* left = cap - 1;
    Shadow result;
    if (visible) {
        const auto loss = [this, z](Ray ray) {
            // Distances are measured in blocks, independent of missing chunks.
            // Store Z+1 so zero always means that the ray is clear.
            const auto fade = [z](int hit) {
                if (!hit) return 0.f;
                return std::clamp((shadowReach - (hit - 1 - z)) / 8.f, 0.f, 1.f);
            };
            return strength_ * std::max(fade(ray.solid), .55f * fade(ray.leaves));
        };
        result = {loss(*cap), loss(*left)};
    }
    // Sample before inserting this cube. Gaps are left intact, including
    // the air between a floating structure and the ground below it.
    if (!entry.is_water) {
        const auto hit = static_cast<std::uint8_t>(z + 1);
        if (entry.tint_kind == bl::biome_tint_kind::leaves)
            cap->leaves = left->leaves = hit;
        else
            cap->solid = left->solid = hit;
    }
    return result;
}

void oblique::SunStrip::seed(bl::chunk& chunk, int rz, const MapFilter& filter, QRect clip) {
    const FilteredChunk voxels{chunk, filter, clip};
    for (int x = 0; x < 16; ++x) {
        for (int z = 15; z >= 0; --z) {
            for (int y = voxels.top; y >= voxels.bottom; --y) {
                const auto* entry = voxels.at(x, y, z);
                if (!entry || entry->is_water) continue;
                (void)sampleAndCast(x, y, rz * 16 + z, *entry, false);
            }
        }
    }
}

oblique::Projection oblique::projection(const MapFilter& filter, bool caves) {
    if (caves) return {minY, maxY, 16};
    if (filter.enable_layer_) return {filter.layer, filter.layer, filter.layer + 1};
    return {minY, maxY, referenceY};
}

QRectF oblique::Projection::bounds(QRectF blocks) const {
    const QPointF lo(project(blocks.bottomLeft()).x(), project(blocks.topLeft()).y() - 2.0 * (top + 1 - origin));
    const QPointF hi(project(blocks.topRight()).x(), project(blocks.bottomRight()).y() + 2.0 * (origin - bottom));
    return {lo * pixelScale, hi * pixelScale};
}

QRectF oblique::Projection::sourceBounds(QRectF projected) const {
    const double low = bottom - origin, high = top + 1 - origin;
    return {QPointF(inverse(projected.topLeft()).x() + low, inverse(projected.topRight()).y() + low),
            QPointF(inverse(projected.bottomRight()).x() + high, inverse(projected.bottomLeft()).y() + high)};
}

QRect oblique::regionWindow(QPointF centerChunks, QSize viewport, double pixelsPerChunk) {
    // Invert the corners at both extremes of the supported height range.
    const double radius = inverse(QPointF(viewport.width(), viewport.height())).x() * 8.0 / pixelsPerChunk;
    const auto index = [](double p) { return int(std::floor(p / side)); };
    const QPointF center = centerChunks * 16;
    const double lo = minY - referenceY - radius;
    const double hi = maxY + 1 - referenceY + radius;
    return QRect(QPoint(index(center.x() + lo), index(center.y() + lo)), QPoint(index(center.x() + hi), index(center.y() + hi)));
}

void oblique::drawChunk(QImage& image, const ChunkRegion& region, bl::chunk& chunk, int rx, int rz, SunStrip* sun, const MapFilter& filter,
                        const RenderStyle& style, QRect clip, QImage* surface) {
    if (image.isNull()) {
        image = QImage(width, height, QImage::Format_ARGB32_Premultiplied);
        if (image.isNull()) return;
        image.fill(0);
        if (surface) {
            // Each RGB texel stores two 12-bit triangle codes. Zero means no hit.
            *surface = QImage(width / 2, height, QImage::Format_RGB32);
            surface->fill(Qt::black);
        }
    }
    auto* pixels = reinterpret_cast<QRgb*>(image.bits());
    auto* faces = surface ? reinterpret_cast<QRgb*>(surface->bits()) : nullptr;
    const FilteredChunk voxels{chunk, filter, clip};
    const bool caves = region.obliqueLayer == MapLayer::Cave;
    const bool biomes = region.obliqueLayer == MapLayer::Biome;
    const float ao = style.ao.strength * (caves ? .65f : 1.f);
    // Match daylight() on top faces. Walls receive less sunlight and keep cool sky fill in shadow.
    const float sunShare = std::max(.5f, shadowStrength(style));
    const QVector3D sky = QVector3D(.83f, .98f, 1.21f) * (1.f - sunShare);
    const QVector3D capLight = caves ? QVector3D(1.04f, 1.06f, 1.1f) : QVector3D(1.03f, 1.f, .95f);
    const QVector3D leftLight = caves ? QVector3D(.91f, .94f, 1.f) : QVector3D(.94f, .86f, .74f);
    const QVector3D rightLight = caves ? QVector3D(.74f, .8f, .9f) : QVector3D(.54f, .62f, .76f);
    const QVector3D capSun = (capLight - sky) / sunShare;
    const QVector3D leftSun = (leftLight - sky * .85f) / sunShare;
    // Keep a shallow cut below the detected floor. Deep solid columns
    // would hide passages behind the foreground edge of the cutaway.
    constexpr int cutDepth = 4;
    // Chunks, columns and blocks are visited front to back. Each ray has
    // monotonically decreasing X, Z and Y, so the first opaque pixel wins.
    for (int x = 15; x >= 0; --x) {
        for (int z = 15; z >= 0; --z) {
            const int bx = rx * 16 + x, bz = rz * 16 + z;
            const auto& info = region.tips_info_[bx][bz];
            if (caves && !info.gpu_biome_visible) continue;
            const int top = voxels.checkBlocks && !caves ? voxels.top : std::min(voxels.top, int(info.height));
            const int bottom = caves ? std::max(voxels.bottom, top - cutDepth + 1) : voxels.bottom;
            const int u = side * 2 + 2 * (bx - bz);
            for (int y = top; y >= bottom; --y) {
                const int v = bx + bz + 2 * (maxY - y);
                QRgb* p = pixels + v * width + u;
                // Each horizontal texel pair encodes two triangles. The cap
                // takes the inner slots, the walls fill the outer slots.
                // A hidden block can still cast a shadow on another column.
                const bool hidden = p[-1] && p[0] && p[width - 2] && p[width - 1] && p[width] && p[width + 1] && p[2 * width - 2] &&
                                    p[2 * width - 1] && p[2 * width] && p[2 * width + 1] && p[3 * width - 1] && p[3 * width];
                if (hidden && !sun) continue;
                const auto* entry = voxels.at(x, y, z);
                if (!entry) continue;
                SunStrip::Shadow shadow;
                if (sun) shadow = sun->sampleAndCast(x, y, bz, *entry, !hidden);
                if (hidden) continue;
                QRgb c;
                if (biomes) {
                    const auto rgb = bl::get_biome_color(chunk.get_biome(x, y, z));
                    c = qRgb(rgb.r, rgb.g, rgb.b);
                } else {
                    c = blockColor(*entry, info);
                }
                // Probe the air outside each face. Water transmits light and
                // foliage provides softer cover than a solid overhang.
                const auto cover = [&](int dx, int dy, int dz) {
                    const int nx = x + dx, nz = z + dz;
                    if (nx < 0 || nx >= 16 || nz < 0 || nz >= 16) return 0.f;
                    const auto& adjacent = region.tips_info_[bx + dx][bz + dz];
                    if ((!voxels.checkBlocks || caves) && adjacent.height < y + dy) return 0.f;
                    if (caves && (!adjacent.gpu_biome_visible || y + dy <= adjacent.height - cutDepth)) return 0.f;
                    const auto* neighbour = voxels.at(nx, y + dy, nz);
                    if (!neighbour || neighbour->is_water) return 0.f;
                    return neighbour->tint_kind == bl::biome_tint_kind::leaves ? .55f : 1.f;
                };
                float overhead = 0, west = 0, east = 0, north = 0, south = 0, corner = 0, leftBase = 0, rightBase = 0;
                if (ao > 0.f) {
                    west = cover(-1, 1, 0);
                    east = cover(1, 1, 0);
                    north = cover(0, 1, -1);
                    south = cover(0, 1, 1);
                    if (y < top) overhead = std::max({cover(0, 2, 0), .8f * cover(0, 3, 0), .55f * cover(0, 5, 0)});
                    if (!p[width - 2] || !p[width + 1] || !p[3 * width - 1] || !p[3 * width]) {
                        corner = cover(1, 0, 1);
                        leftBase = cover(0, -1, 1);
                        rightBase = cover(1, -1, 0);
                    }
                }
                const float sky = ao * 1.6f * overhead;
                // The four packed triangles are parts of one planar face.
                // Keep their mean occlusion without exposing the triangulation.
                const float capAO = sky + .5f * ao * (west + east + north + south);
                const QRgb cap = shade(c, capLight - capSun * shadow.cap, capAO, style.color);
                const float leftAO = sky + ao * (south + .6f * corner + .7f * leftBase);
                const float rightAO = sky + ao * (east + .6f * corner + .7f * rightBase);
                const QRgb left = shade(c, leftLight - leftSun * shadow.left, leftAO, style.color);
                const QRgb right = shade(c, rightLight, rightAO, style.color);
                const auto put = [&](int i, QRgb value, Face face) {
                    if (p[i]) return;
                    p[i] = value;
                    if (faces) {
                        const int index = v * width + u + i;
                        const unsigned code = (unsigned(face) << 9) | unsigned(y - minY);
                        faces[index / 2] |= code << ((index & 1) ? 0 : 12);
                    }
                };
                for (int row : {0, width}) {
                    put(row - 1, cap, Face::Top);
                    put(row, cap, Face::Top);
                    put(row + width - 2, left, Face::South);
                    put(row + width + 1, right, Face::East);
                    put(row + 2 * width - 1, left, Face::South);
                    put(row + 2 * width, right, Face::East);
                }
            }
        }
    }
}

void oblique::crop(QImage& image, int originY, QImage* surface) {
    if (image.isNull()) return;
    const auto empty = [&image](int y) {
        const auto* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        return std::none_of(row, row + width, [](QRgb c) { return c != 0; });
    };
    int first = 0, last = height - 1;
    while (first < last && empty(first)) ++first;
    while (last > first && empty(last)) --last;
    // Preserve diagonal parity for the fragment shader.
    first -= first % 2;
    image = image.copy(0, first, width, last - first + 1);
    image.setOffset(QPoint(-2 * side, first - 2 * (maxY + 1 - originY)));
    if (surface && !surface->isNull()) {
        *surface = surface->copy(0, first, width / 2, image.height());
        surface->setOffset({0, first});
    }
}

std::optional<oblique::Hit> oblique::pick(const QImage& surface, QPointF point) {
    const double u = point.x() * .5;
    const int i = int(std::floor(u)), j = int(std::floor(point.y()));
    if (!surface.valid(i, j)) return {};
    // Match the shader's diagonal and choose a point strictly inside that triangle.
    const double fy = point.y() - j;
    const bool right = u - i >= (((i + j) & 1) ? 1.0 - fy : fy);
    const unsigned code = (surface.pixel(i, j) >> (right ? 0 : 12)) & 0xfff;
    if (!code) return {};
    const auto face = Face(code >> 9);
    const int y = int(code & 511) + minY;
    const double difference = i + (right ? .75 : .25) - side;
    const double sum = j + .5 + surface.offset().y() + 2 * (y - maxY);
    // Intersect the ray with the cap, then slide back to the visible wall.
    double x = (sum + difference) * .5, z = (sum - difference) * .5;
    if (face == Face::South) {
        x -= z - std::floor(z);
        z -= 1;
    } else if (face == Face::East) {
        z -= x - std::floor(x);
        x -= 1;
    }
    return Hit{int(std::floor(x)), y, int(std::floor(z)), face};
}

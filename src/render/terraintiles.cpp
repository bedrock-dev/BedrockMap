#include "render/terraintiles.h"

#include <QColor>
#include <QtEndian>
#include <algorithm>
#include <cmath>

#include "color.h"
#include "render/gpurenderoptions.h"

namespace {
    static_assert(static_cast<int>(bl::biome_tint_kind::grass) == 3);
    using Rgb = std::array<float, 3>;

    struct ColorTables {
        float linear[256];
        uchar srgb[4097];
        Rgb tint[4][256];

        ColorTables() {
            for (int i = 0; i < 256; ++i) {
                const float x = i / 255.f;
                linear[i] = x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f);
            }
            for (int i = 0; i <= 4096; ++i) {
                const float x = i / 4096.f;
                const float encoded = x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow(x, 1.f / 2.4f) - 0.055f;
                srgb[i] = static_cast<uchar>(std::lround(255.f * encoded));
            }
            // Keep in sync with paletteTint in terrain_material.glsl.
            const auto brighten = [](uchar c) { return std::min(1.f, c * (1.30f / 255.f)); };
            for (int kind = 0; kind < 4; ++kind) {
                for (int id = 0; id < 256; ++id) {
                    const auto c = bl::get_biome_tint_color(static_cast<bl::biome>(id), static_cast<bl::biome_tint_kind>(kind));
                    tint[kind][id] = {brighten(c.r), brighten(c.g), brighten(c.b)};
                }
            }
        }
    };

    void writeTexel(uchar* color, uchar* surface, QRgb rgb, int coverage, unsigned lowerCode, int top, unsigned metadata, unsigned flags) {
        color[0] = qRed(rgb);
        color[1] = qGreen(rgb);
        color[2] = qBlue(rgb);
        color[3] = coverage;
        const unsigned high = terrain_height_codec::encodeHeight(top);
        const unsigned low = high ? lowerCode : terrain_height_codec::void_marker;
        qToLittleEndian<quint32>(low | (high << 10) | (metadata << 20) | (flags << 28), surface);
    }

    QRgb biomeColor(bl::biome id) {
        const auto c = bl::get_biome_color(id);
        return qRgb(c.r, c.g, c.b);
    }

    void buildDetail(const ChunkRegion& region, TerrainTileSnapshot& tile, QRgb voidColor, bool enableShadowGaps) {
        const bool biome = tile.layer == 1;
        const bool shadowGaps = tile.layer == 0 && enableShadowGaps;
        for (int z = 0; z < tile.color.height(); ++z) {
            auto* color = tile.color.scanLine(z);
            auto* surface = tile.surface.scanLine(z);
            for (int x = 0; x < tile.color.width(); ++x) {
                const auto& info = region.tips_info_[x][z];
                const bool missing = !region.chunk_bit_map_.test((x / 16) * constant::RW + z / 16);
                const int grey = (((x / 64) ^ (z / 64)) & 1) ? 40 : 20;
                QRgb rgb = missing ? qRgb(grey, grey, grey) : voidColor;
                if (biome) {
                    if (info.gpu_biome_visible && info.height > -128) rgb = biomeColor(info.biome);
                } else if (info.gpu_base_color) {
                    rgb = info.gpu_base_color;
                }
                unsigned flags = biome ? 0 : terrain_material_flags::forTips(info);
                if (missing) flags |= terrain_material_flags::missing_chunk;
                const unsigned lower =
                    shadowGaps && !info.gpu_water_overlay ? info.shadow_gap : terrain_height_codec::encodeHeight(info.solid_height);
                writeTexel(color + 4 * x, surface + 4 * x, rgb, 255, lower, info.height, info.biome, flags);
            }
        }
    }

    // Sum the leaves of the aligned 2x2 reductions directly. This gives each
    // valid block equal weight even at void edges, without intermediate images
    // or quantizing each level. Never blend categorical biome colours.
    struct Footprint {
        int valid{}, missing{}, heightSum{}, peak{-128}, peakCount{};
        float light{};
        float linear[3]{};

        void addMaterial(const BlockTipsInfo& info, const GpuRenderOptions& gpu, const ColorTables& tables, QRgb fallback) {
            const QRgb base = info.gpu_base_color ? info.gpu_base_color : fallback;
            const auto& tint = tables.tint[info.gpu_tint_kind][info.biome];
            float rgb[] = {qRed(base) * tint[0], qGreen(base) * tint[1], qBlue(base) * tint[2]};
            if (info.gpu_tint_kind == static_cast<uchar>(bl::biome_tint_kind::grass) && gpu.grass_height_enabled) {
                const float t = std::clamp((info.height - gpu.grass_height_base) / gpu.grass_height_range, 0.f, 1.f);
                for (int i = 0; i < 3; ++i) rgb[i] += (255.f * gpu.grass_height_color[i] - rgb[i]) * t;
            }
            if (info.gpu_water_overlay) {
                const auto& water = tables.tint[static_cast<int>(bl::biome_tint_kind::water)][info.biome];
                const int depth = std::max(0, info.height - info.solid_height);
                // Keep the depth curve in sync with surfaceMaterial in terrain_material.glsl.
                const float shallow = std::clamp((5.f - depth) * 0.25f, 0.f, 1.f);
                const float deep = std::clamp((depth - 3.f) / 18.f, 0.f, 1.f);
                const float opacity = std::min(0.94f, 0.34f + 0.12f * depth);
                constexpr Rgb shoreGain{0.02f, 0.16f, 0.10f}, absorption{0.38f, 0.42f, 0.08f};
                for (int i = 0; i < 3; ++i) {
                    const float tintScale = 1.f + shoreGain[i] * shallow - absorption[i] * deep;
                    rgb[i] += (255.f * gpu.water_base_color[i] * water[i] * tintScale - rgb[i]) * opacity;
                }
                light += std::max(0.f, 1.f - 0.2f * depth);
            } else {
                light += 1.f;
            }
            for (int i = 0; i < 3; ++i) linear[i] += tables.linear[std::clamp(static_cast<int>(rgb[i] + 0.5f), 0, 255)];
        }
    };

    void buildCoarse(const ChunkRegion& region, TerrainTileSnapshot& tile, QRgb voidColor, const GpuRenderOptions& gpu) {
        static const ColorTables tables;
        const int bp = tile.blocks_per_texel;
        const int area = bp * bp;
        const bool biome = tile.layer == 1;
        constexpr int filtered = 256;
        for (int z = 0; z < tile.color.height(); ++z) {
            auto* color = tile.color.scanLine(z);
            auto* surface = tile.surface.scanLine(z);
            for (int x = 0; x < tile.color.width(); ++x) {
                Footprint f;
                int votes[257];
                if (biome) std::fill_n(votes, 257, 0);
                int winner = filtered;
                for (int i = x * bp; i < (x + 1) * bp; ++i) {
                    for (int j = z * bp; j < (z + 1) * bp; ++j) {
                        const auto& info = region.tips_info_[i][j];
                        if (info.height <= -128) {
                            if (!region.chunk_bit_map_.test((i / 16) * constant::RW + j / 16)) ++f.missing;
                            continue;
                        }
                        ++f.valid;
                        f.heightSum += info.height;
                        if (info.height > f.peak) {
                            f.peak = info.height;
                            f.peakCount = 1;
                        } else if (info.height == f.peak) {
                            ++f.peakCount;
                        }
                        if (biome) {
                            const int id = info.gpu_biome_visible ? static_cast<int>(info.biome) : filtered;
                            ++votes[id];
                            if (votes[id] > votes[winner]) winner = id;
                        } else {
                            f.addMaterial(info, gpu, tables, voidColor);
                        }
                    }
                }
                if (!f.valid) {
                    writeTexel(color + 4 * x, surface + 4 * x, voidColor, 255, 0, -128, 0,
                               f.missing == area ? terrain_material_flags::missing_chunk : 0);
                    continue;
                }
                const float inv = 1.f / f.valid;
                const auto channel = [&](int i) {
                    return tables.srgb[std::min(4096, static_cast<int>(f.linear[i] * inv * 4096.f + 0.5f))];
                };
                const QRgb rgb = biome ? (winner == filtered ? voidColor : biomeColor(static_cast<bl::biome>(winner)))
                                       : qRgb(channel(0), channel(1), channel(2));
                const int coverage = std::max(1, (255 * f.valid + area / 2) / area);
                const unsigned weight = biome ? 7u : static_cast<unsigned>(std::lround(f.light * inv * 7.f));
                writeTexel(color + 4 * x, surface + 4 * x, rgb, coverage, terrain_height_codec::encodeHeight(f.peak),
                           std::lround(f.heightSum * inv), (255 * f.peakCount + f.valid / 2) / f.valid, weight);
            }
        }
    }
}  // namespace

int TerrainTiles::texelsPerRegion(int blocks_per_texel) {
    return std::max(1, terrain_render_config::region_blocks / std::max(1, blocks_per_texel));
}

TerrainTileSnapshot TerrainTiles::buildSnapshot(const ChunkRegion& region, const region_pos& pos, int blocks_per_texel, int layer,
                                                const setting::Settings& settings, TerrainProjection projection) {
    if (projection == TerrainProjection::Oblique) {
        if (region.obliqueLayer != layer) return {};
        return {pos, 1, layer, region.obliqueImage, {}, region.chunk_bit_map_.any(), {}, projection};
    }
    const int bp = std::clamp(blocks_per_texel, 1, terrain_render_config::max_blocks_per_texel);
    const int side = texelsPerRegion(bp);
    TerrainTileSnapshot tile{pos,
                             bp,
                             layer,
                             QImage(side, side, QImage::Format_RGBA8888),
                             QImage(side, side, QImage::Format_RGBA8888),
                             region.chunk_bit_map_.any(),
                             region.HSAs_};
    if (tile.color.isNull() || tile.surface.isNull()) return tile;
    const QRgb voidColor = QColor(settings.voidMapColor).rgb();
    if (bp == 1)
        buildDetail(region, tile, voidColor, settings.gpuShadowGaps);
    else
        buildCoarse(region, tile, voidColor, gpuRenderOptionsFromSettings(settings));
    return tile;
}

QImage TerrainTiles::biomePaletteImage() {
    QImage image(256, 3, QImage::Format_RGBA8888);
    const bl::biome_tint_kind kinds[] = {bl::biome_tint_kind::water, bl::biome_tint_kind::leaves, bl::biome_tint_kind::grass};
    for (int row = 0; row < 3; ++row) {
        for (int id = 0; id < 256; ++id) {
            const auto color = bl::get_biome_tint_color(static_cast<bl::biome>(id), kinds[row]);
            image.setPixelColor(id, row, QColor(color.r, color.g, color.b, 255));
        }
    }
    return image;
}

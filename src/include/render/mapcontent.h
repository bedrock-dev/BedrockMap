#pragma once
#include "loader/mapfilter.h"

enum class TerrainProjection { TopDown, Oblique };
struct MapLayers {
    enum LayerType { Terrain, Biome, Cave };
};
using MapLayer = MapLayers::LayerType;

struct MapContent {
    int dimension{};
    MapLayer layer{MapLayer::Terrain};
    TerrainProjection projection{TerrainProjection::TopDown};
    MapFilter filter;
    bool transparentVoid{};
    bool outline{};

    [[nodiscard]] bool oblique() const { return projection == TerrainProjection::Oblique; }
};

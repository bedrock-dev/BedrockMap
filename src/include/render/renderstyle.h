#pragma once

#include <QString>

/// Terrain appearance shared by interactive and offline rendering.
/// Camera, world filters and resource budgets belong to the caller.
struct RenderStyle {
    struct AmbientOcclusion {
#ifdef Q_OS_ANDROID
        float strength{0.0f};
#else
        float strength{0.15f};
#endif
        int steps{8};
    } ao;

    struct Shadow {
#ifdef Q_OS_ANDROID
        float strength{0.0f};
        bool gaps{false};
#else
        float strength{0.7f};
        bool gaps{true};
#endif
        int step{8};  // Shader ray step is 2.0 / step.
        int level{128};
    } shadow;

    struct Bevel {
        float strength{1.0f};
        float width{1.0f};
    } bevel;

    struct Color {
        float saturation{1.05f};
        float contrast{1.12f};
        float brightness{1.1f};
        float biomeBlendBlocks{8.0f};
    } color;

    struct GrassHeight {
        bool enabled{true};
        float base{80.0f};
        QString color{"#dd2222"};
        float range{320.0f};
    } grass;

    bool transparentWater{true};
    QString voidColor{"#dddddd"};
    QString tileColorScheme{"dark"};

    static constexpr int normalizeAoSteps(int value) { return value <= 2 ? 2 : value <= 4 ? 4 : 8; }
    void normalize();
};

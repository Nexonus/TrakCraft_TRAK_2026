#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

struct TerrainConfig {
    // 2D noise field scales
    float contScale = 1480.5f;
    float erosScale = 550.0f;
    float weirdScale = 925.0f;
    float detailLoScale = 310.0f;
    float detailHiScale = 48.0f;
    float ridgeScale = 160.0f;
    float canyonWarpScale = 500.0f;
    float canyonWarpAmp = 60.0f;

    // Coastline & elevation shaping
    float seaLevel = 62.0f;
    float beachBand = 3.0f;

    // Plateau / terrace controls
    float mesaStrength = 0.0f;      // 0.0 = off, 1.0 = full terrace shaping
    float mesaStepHeight = 10.0f;   // Vertical step height for plateaus/terraces
    float mesaBlendSharpness = 0.25f; // Lower = crisper cliff edges, higher = softer ramp

    // Erosion & ruggedness deformation controls
    float ruggedGain = 1.0f;        // Multiplier on derived ruggedness (clamped to [0, 1])
    float erosionTalusStrength = 6.0f; // Rounds sharp ridge peaks into talus slopes
    float erosionGullyDepth = 8.0f;    // Carves rills/gullies in high-ruggedness zones

    // Sinkhole controls (localized bowls/pits)
    float sinkholeStrength = 0.0f;  // 0.0 = off, >0 = depth of sinkhole depressions
    float sinkholeRadius = 0.10f;   // Controls how tight/frequent pit triggers are

    // Stone pillar controls (exposed rock spires/columns)
    float pillarStrength = 0.0f;    // 0.0 = off, >0 = strength of stone pillar columns
    float pillarDensityBoost = 0.0f;// Extra density boost for steep/tall rock columns

    // Detail, ridges, canyons & 3D density shape
    float detailAmpBase = 3.0f;
    float detailAmpRugged = 14.5f;
    float ridgeHeightScale = 29.25f;
    float canyonCarveDepth = 25.0f;
    float shapeStrengthMin = 0.2f;
    float shapeStrengthMax = 0.7f;

    // Spline control points: {input, output}
    std::vector<std::pair<float, float>> hSpline = {
        {-1.0f, 25.0f}, {-0.45f, 35.0f}, {-0.2f, 58.0f}, {-0.1f, 66.0f},
        {0.3f, 80.0f}, {0.6f, 105.0f}, {1.0f, 130.0f}
    };

    std::vector<std::pair<float, float>> kSpline = {
        {-1.0f, 0.010f}, {-0.3f, 0.018f}, {0.4f, 0.045f}, {1.0f, 0.090f}
    };

    std::vector<std::pair<float, float>> pvSpline = {
        {-1.0f, -10.0f}, {-0.3f, -3.0f}, {0.2f, 5.0f}, {0.7f, 35.0f}, {1.0f, 65.0f}
    };
};

inline TerrainConfig mountainsConfig() {
    TerrainConfig cfg;
    cfg.ridgeScale = 140.0f;
    cfg.detailAmpBase = 4.0f;
    cfg.detailAmpRugged = 20.0f;
    cfg.ridgeHeightScale = 44.0f;
    cfg.erosionTalusStrength = 10.0f;
    cfg.erosionGullyDepth = 12.0f;
    cfg.pillarStrength = 0.35f;
    cfg.pillarDensityBoost = 0.15f;
    cfg.shapeStrengthMin = 0.3f;
    cfg.shapeStrengthMax = 0.85f;
    cfg.hSpline = {
        {-1.0f, 45.0f}, {-0.4f, 65.0f}, {0.0f, 95.0f}, {0.5f, 135.0f}, {1.0f, 175.0f}
    };
    cfg.kSpline = {
        {-1.0f, 0.008f}, {-0.2f, 0.014f}, {0.5f, 0.030f}, {1.0f, 0.060f}
    };
    cfg.pvSpline = {
        {-1.0f, -15.0f}, {-0.2f, 0.0f}, {0.4f, 25.0f}, {0.8f, 55.0f}, {1.0f, 85.0f}
    };
    return cfg;
}

inline TerrainConfig plainsConfig() {
    TerrainConfig cfg;
    cfg.detailAmpBase = 1.5f;
    cfg.detailAmpRugged = 5.0f;
    cfg.ridgeHeightScale = 8.0f;
    cfg.canyonCarveDepth = 10.0f;
    cfg.erosionTalusStrength = 3.0f;
    cfg.erosionGullyDepth = 2.0f;
    cfg.sinkholeStrength = 4.0f;
    cfg.sinkholeRadius = 0.06f;
    cfg.shapeStrengthMin = 0.1f;
    cfg.shapeStrengthMax = 0.35f;
    cfg.hSpline = {
        {-1.0f, 58.0f}, {-0.5f, 64.0f}, {0.0f, 70.0f}, {0.5f, 76.0f}, {1.0f, 84.0f}
    };
    cfg.kSpline = {
        {-1.0f, 0.045f}, {-0.3f, 0.065f}, {0.4f, 0.085f}, {1.0f, 0.110f}
    };
    cfg.pvSpline = {
        {-1.0f, -4.0f}, {-0.3f, -1.0f}, {0.3f, 2.0f}, {1.0f, 8.0f}
    };
    return cfg;
}

inline TerrainConfig lakesConfig() {
    TerrainConfig cfg;
    cfg.seaLevel = 66.0f;
    cfg.beachBand = 2.5f;
    cfg.detailAmpBase = 2.0f;
    cfg.detailAmpRugged = 8.0f;
    cfg.ridgeHeightScale = 14.0f;
    cfg.sinkholeStrength = 10.0f;
    cfg.sinkholeRadius = 0.12f;
    cfg.hSpline = {
        {-1.0f, 32.0f}, {-0.4f, 48.0f}, {-0.1f, 60.0f}, {0.2f, 68.0f}, {0.6f, 82.0f}, {1.0f, 102.0f}
    };
    cfg.kSpline = {
        {-1.0f, 0.020f}, {-0.2f, 0.040f}, {0.5f, 0.075f}, {1.0f, 0.100f}
    };
    cfg.pvSpline = {
        {-1.0f, -14.0f}, {-0.3f, -6.0f}, {0.2f, 2.0f}, {0.7f, 16.0f}, {1.0f, 30.0f}
    };
    return cfg;
}

inline TerrainConfig seasideConfig() {
    TerrainConfig cfg;
    cfg.contScale = 1750.0f;
    cfg.seaLevel = 64.0f;
    cfg.beachBand = 4.0f;
    cfg.detailAmpBase = 2.0f;
    cfg.detailAmpRugged = 9.0f;
    cfg.ridgeHeightScale = 18.0f;
    cfg.pillarStrength = 0.25f;
    cfg.hSpline = {
        {-1.0f, 28.0f}, {-0.35f, 44.0f}, {-0.05f, 63.0f}, {0.15f, 68.0f}, {0.55f, 92.0f}, {1.0f, 120.0f}
    };
    cfg.kSpline = {
        {-1.0f, 0.018f}, {-0.25f, 0.035f}, {0.4f, 0.065f}, {1.0f, 0.095f}
    };
    cfg.pvSpline = {
        {-1.0f, -8.0f}, {-0.3f, -2.0f}, {0.3f, 6.0f}, {0.8f, 24.0f}, {1.0f, 42.0f}
    };
    return cfg;
}

inline TerrainConfig badlandsConfig() {
    TerrainConfig cfg;
    cfg.mesaStrength = 0.85f;
    cfg.mesaStepHeight = 12.0f;
    cfg.mesaBlendSharpness = 0.15f;
    cfg.canyonWarpScale = 420.0f;
    cfg.canyonWarpAmp = 85.0f;
    cfg.canyonCarveDepth = 36.0f;
    cfg.pillarStrength = 0.65f;
    cfg.pillarDensityBoost = 0.20f;
    cfg.sinkholeStrength = 8.0f;
    cfg.sinkholeRadius = 0.08f;
    cfg.detailAmpBase = 2.5f;
    cfg.detailAmpRugged = 12.0f;
    cfg.ridgeHeightScale = 22.0f;
    cfg.hSpline = {
        {-1.0f, 42.0f}, {-0.4f, 56.0f}, {0.0f, 76.0f}, {0.5f, 104.0f}, {1.0f, 132.0f}
    };
    cfg.kSpline = {
        {-1.0f, 0.015f}, {-0.2f, 0.030f}, {0.4f, 0.060f}, {1.0f, 0.090f}
    };
    cfg.pvSpline = {
        {-1.0f, -8.0f}, {-0.3f, 0.0f}, {0.3f, 12.0f}, {1.0f, 34.0f}
    };
    return cfg;
}

inline TerrainConfig makeTerrainConfig(const std::string& presetName) {
    std::string key = presetName;
    std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (key == "mountains" || key == "mountain") return mountainsConfig();
    if (key == "plains" || key == "plain")       return plainsConfig();
    if (key == "lakes" || key == "lake")         return lakesConfig();
    if (key == "seaside" || key == "coast")      return seasideConfig();
    if (key == "badlands" || key == "mesa")      return badlandsConfig();
    return TerrainConfig{};
}
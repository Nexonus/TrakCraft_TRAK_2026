#pragma once
#include <FastNoise/FastNoise.h>
#include <glm/glm.hpp>
#include <algorithm>
#include <iostream>
#include <vector>
#include <cmath>

#include "chunk.h"
#include "block.h"
#include "write_npy.cpp"

using Node = FastNoise::SmartNode<>;

class TerrainGenerator {
public:
    // Experimental:
    struct ColumnMetrics {
        float offset;
        float carveFloor;
        float rugged;
        float k;
        float shapeStrength;
    };

    static Node makeField(float scale, int octaves) {
        auto s = FastNoise::New<FastNoise::SuperSimplex>();
        s->SetScale(scale);
        auto f = FastNoise::New<FastNoise::FractalFBm>();
        f->SetSource(s);
        f->SetOctaveCount(octaves);
        return f;
    }

    explicit TerrainGenerator(int seed) : m_seed(seed) {
        // Base:
        m_cont  = makeField(1480.5f, 4);
        m_eros  = makeField(550.0f, 4);
        m_weird = makeField(925.0f, 3);
        m_canyon = makeField(155.0f, 2);

        // Details:
        m_detailLo = makeField(310.0f, 4);
        m_detailHi = makeField(96.0f, 3); 
        // Constructor:
        {
            auto s = FastNoise::New<FastNoise::Simplex>();
            s->SetScale(160.0f);
            auto r = FastNoise::New<FastNoise::FractalRidged>();
            r->SetSource(s);
            r->SetOctaveCount(4);
            m_ridge = r;

            auto canyonWarp = FastNoise::New<FastNoise::DomainWarpGradient>();
            canyonWarp->SetSource(makeField(500.0f, 2));
            canyonWarp->SetWarpAmplitude(60.0f);
            canyonWarp->SetScale(150.0f);
            m_canyon = canyonWarp;
        }
        m_shape = buildShape();

        // This is basically our spline for surface height: So for an x value of -1.0 we're setting world height to 25, then -0.45 it's h=35 etc.
        m_hSpline.pts  = { {-1.0f, 25}, {-0.45f, 35}, {-0.2f, 58}, {-0.1f, 66}, {0.3f, 80}, {0.6f, 105}, {1.0f, 130} };
        // Erosion spline - high factor -> flatter terrain, smaller = peaks.
        m_kSpline.pts = { {-1.0f, 0.010f}, {-0.3f, 0.018f}, {0.4f, 0.045f}, {1.0f, 0.090f} };
        // Peaks and valleys for extra height and depth:
        m_pvSpline.pts = { {-1.0f, -10}, {-0.3f, -3}, {0.2f, 5}, {0.7f, 35}, {1.0f, 65} };
    }
    void fill(Chunk& chunk) const {
        constexpr int N = CHUNK_X * CHUNK_Z;
        static thread_local std::vector<float> n(CHUNK_X * kGenHeight * CHUNK_Z);

        float C[N], E[N], W[N], DL[N], DH[N], RG[N], CN[N];

        float wx = static_cast<float>(chunk.coord.x * CHUNK_X);
        float wz = static_cast<float>(chunk.coord.y * CHUNK_Z);

        // Base for world:
        m_cont->GenUniformGrid2D(C, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 1);
        m_eros->GenUniformGrid2D(E, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 2);
        m_weird->GenUniformGrid2D(W, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 3);
        // Detail grids:
        m_detailLo->GenUniformGrid2D(DL, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 4);
        m_detailHi->GenUniformGrid2D(DH, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 5);
        m_ridge->GenUniformGrid2D(RG, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 6);
        // Canyon:
        m_canyon->GenUniformGrid2D(CN, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 7);

        m_shape->GenUniformGrid3D(n.data(), wx, 0.0f, wz, CHUNK_X, kGenHeight, CHUNK_Z, 1.0f, 1.0f, 1.0f, m_seed);

        for (int z = 0; z < CHUNK_Z; ++z)
        for (int x = 0; x < CHUNK_X; ++x) {
            int i = x + z * CHUNK_X;
            const ColumnMetrics m = computeColumnMetrics(C[i], E[i], W[i], DL[i], DH[i], RG[i], CN[i]);

            float inland = glm::clamp((C[i] + 0.1f) / 0.4f, 0.0f, 1.0f);
            float canyon = (1.0f - glm::smoothstep(0.02f, 0.09f, std::fabs(CN[i]))) * inland;

            int depth = 0;
            bool carved = false;
            for (int y = kGenHeight - 1; y >= 0; --y) {
                if (y == 0) { chunk.set(x, y, z, BlockType::Mantle); continue; }

                float noise = n[x + y * CHUNK_X + z * CHUNK_X * kGenHeight];
                float density = (m.offset - static_cast<float>(y)) * m.k + noise * m.shapeStrength;

                if (density <= 0.0f || static_cast<float>(y) > m.carveFloor) {
                    if (density > 0.0f) carved = true;
                    chunk.set(x, y, z, BlockType::Air);
                    depth = 0;
                    continue;
                }
                BlockType b = blockFor(depth++);
                if (carved && canyon < 0.95f) b = BlockType::Dirt;
                chunk.set(x, y, z, b);
            }
        }
    }
    // EXPERIMENTAL:
    void exportPatchFeaturesNpy(const std::string& path, int startChunkX, int startChunkZ, int numChunksX, int numChunksZ) const {
        constexpr int kChannels = 4;
        const int W = numChunksX * CHUNK_X;
        const int H = numChunksZ * CHUNK_Z;
        const size_t planeSize = static_cast<size_t>(H) * W;

        std::vector<float> buf(static_cast<size_t>(kChannels) * planeSize, 0.0f);
        std::vector<float> n(static_cast<size_t>(CHUNK_X) * kGenHeight * CHUNK_Z);

        constexpr int N = CHUNK_X * CHUNK_Z;
        std::vector<float> C(N), E(N), Wv(N), DL(N), DH(N), RG(N), CN(N);

        for (int cz = 0; cz < numChunksZ; ++cz) {
            for (int cx = 0; cx < numChunksX; ++cx) {
                float wx = static_cast<float>((startChunkX + cx) * CHUNK_X);
                float wz = static_cast<float>((startChunkZ + cz) * CHUNK_Z);

                m_cont->GenUniformGrid2D(C.data(), wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 1);
                m_eros->GenUniformGrid2D(E.data(), wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 2);
                m_weird->GenUniformGrid2D(Wv.data(), wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 3);
                m_detailLo->GenUniformGrid2D(DL.data(), wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 4);
                m_detailHi->GenUniformGrid2D(DH.data(), wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 5);
                m_ridge->GenUniformGrid2D(RG.data(), wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 6);
                m_canyon->GenUniformGrid2D(CN.data(), wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 7);
                m_shape->GenUniformGrid3D(n.data(), wx, 0.0f, wz, CHUNK_X, kGenHeight, CHUNK_Z, 1.0f, 1.0f, 1.0f, m_seed);

                for (int z = 0; z < CHUNK_Z; ++z) {
                    for (int x = 0; x < CHUNK_X; ++x) {
                        int i = x + z * CHUNK_X;
                        const ColumnMetrics m = computeColumnMetrics(C[i], E[i], Wv[i], DL[i], DH[i], RG[i], CN[i]);

                        float topY = 0.0f;
                        for (int y = kGenHeight - 1; y >= 1; --y) {
                            float noise = n[x + y * CHUNK_X + z * CHUNK_X * kGenHeight];
                            float density = (m.offset - static_cast<float>(y)) * m.k + noise * m.shapeStrength;
                            if (density > 0.0f && static_cast<float>(y) <= m.carveFloor) {
                                topY = static_cast<float>(y);
                                break;
                            }
                        }

                        size_t idx = static_cast<size_t>(cz * CHUNK_Z + z) * W + static_cast<size_t>(cx * CHUNK_X + x);
                        buf[0 * planeSize + idx] = topY;
                        buf[1 * planeSize + idx] = m.offset;
                        buf[2 * planeSize + idx] = m.carveFloor;
                        buf[3 * planeSize + idx] = m.rugged;
                    }
                }
            }
        }

        writeNpyFloat3D(path, buf.data(), kChannels, H, W);
    }
private:
    //Mandatory below - Spline definition for terrain control:
    struct Spline {
            std::vector<std::pair<float, float>> pts;
            float eval(float x) const {
                if (x <= pts.front().first) return pts.front().second;
                if (x >= pts.back().first)  return pts.back().second;
                for (size_t i = 1; i < pts.size(); ++i) {
                    if (x < pts[i].first) {
                        float t = (x - pts[i-1].first) / (pts[i].first - pts[i-1].first);
                        t = t * t * (3.0f - 2.0f * t);
                        return pts[i-1].second + t * (pts[i].second - pts[i-1].second);
                    }
                }
                return pts.back().second;
            }
        };
    
    static BlockType blockFor(int depth){
        if (depth == 0) return BlockType::Grass;
        if (depth <= 3) return BlockType::Dirt;
        return BlockType::Stone;
    }
    Node m_cont, m_eros, m_weird; // Continentallness, Erosion, Weirdness
    Node m_shape;
    Node m_detailLo, m_detailHi;
    Node m_ridge;
    Node m_canyon;

    Spline m_hSpline, m_kSpline, m_pvSpline; // pv - peaks and valleys
    static constexpr int kGenHeight = CHUNK_Y;
    static_assert(kGenHeight <= CHUNK_Y, "kGenHeight must fit in the chunk height.");

    static Node buildShape(){
        // Super simplex - generally we're recreating the web editor setup since the export didnt work out
        // https://auburn.github.io/fastnoise2nodeeditor/
        // Super Simplex - Chain A
        auto ss = FastNoise::New<FastNoise::SuperSimplex>();
        ss -> SetScale(220.0f);
        ss -> SetSeedOffset(0);
        ss -> SetOutputMin(-0.95f);
        ss -> SetOutputMax(0.985f);

        auto fbmSS = FastNoise::New<FastNoise::FractalFBm>();
        fbmSS -> SetSource(ss);
        fbmSS -> SetGain(0.55f);
        fbmSS -> SetWeightedStrength(1.0f);
        fbmSS -> SetOctaveCount(3);
        fbmSS -> SetLacunarity(2.5f);

        auto rotDomainSS = FastNoise::New<FastNoise::DomainRotatePlane>();
        rotDomainSS -> SetSource(fbmSS);
        rotDomainSS -> SetRotationType(FastNoise::PlaneRotationType::ImproveXZPlanes);

        auto axisScale = FastNoise::New<FastNoise::DomainAxisScale>();
        axisScale -> SetSource(rotDomainSS);
        axisScale -> SetScaling<FastNoise::Dim::X>(0.88f);

        // very simple, basically it's gradient - noise -> gives us mountains (we're cutting off the lower 3D part).
        
        // Perlin + Simplex for mass addition:
        auto per = FastNoise::New<FastNoise::Perlin>();
        per -> SetScale(24.5f);
        per -> SetSeedOffset(0);
        per -> SetOutputMin(-0.520f);
        per -> SetOutputMax(0.885f);

        auto fbmPer = FastNoise::New<FastNoise::FractalFBm>();
        fbmPer -> SetSource(per);
        fbmPer -> SetGain(0.42f);
        fbmPer -> SetWeightedStrength(1.0f);
        fbmPer -> SetOctaveCount(2);
        fbmPer -> SetLacunarity(2.15f);

        auto rotDomainPer = FastNoise::New<FastNoise::DomainRotatePlane>();
        rotDomainPer -> SetSource(fbmPer);
        rotDomainPer -> SetRotationType(FastNoise::PlaneRotationType::ImproveXZPlanes);

        auto sim = FastNoise::New<FastNoise::Simplex>();
        sim -> SetScale(221.8f);
        sim -> SetSeedOffset(0);
        sim -> SetOutputMin(-0.845f);
        sim -> SetOutputMax(0.915f);

        auto fbmRidgedSim = FastNoise::New<FastNoise::FractalRidged>();
        fbmRidgedSim -> SetSource(sim);
        fbmRidgedSim -> SetGain(0.57f);
        fbmRidgedSim -> SetWeightedStrength(1.0f);
        fbmRidgedSim -> SetOctaveCount(3);
        fbmRidgedSim -> SetLacunarity(2.68f);
        
        auto rotDomainSim = FastNoise::New<FastNoise::DomainRotatePlane>();
        rotDomainSim -> SetSource(fbmRidgedSim);
        rotDomainSim -> SetRotationType(FastNoise::PlaneRotationType::ImproveXZPlanes);
        
        auto detailPer = FastNoise::New<FastNoise::Multiply>();
        detailPer->SetLHS(rotDomainPer);
        detailPer->SetRHS(0.012f);

        auto detailSim = FastNoise::New<FastNoise::Multiply>();
        detailSim->SetLHS(rotDomainSim);
        detailSim->SetRHS(0.025f);

        auto addDetail = FastNoise::New<FastNoise::Add>();
        addDetail -> SetLHS(detailPer);
        addDetail -> SetRHS(detailSim);

        auto smoothDetail = FastNoise::New<FastNoise::Multiply>();
        smoothDetail -> SetLHS(addDetail);
        smoothDetail -> SetRHS(0.792f);

        // We're getting rid of gradient for spline control.

        auto shape = FastNoise::New<FastNoise::Subtract>();
        shape -> SetLHS(smoothDetail);
        shape -> SetRHS(axisScale);
        return shape;
    }
    int m_seed;

    ColumnMetrics computeColumnMetrics(float c, float e, float w, float dl, float dh, float rg, float cn) const {
        float pv = 1.0f - std::fabs(3.0f * std::fabs(w) - 2.0f);
        float inland = glm::clamp((c + 0.1f) / 0.4f, 0.0f, 1.0f);
        float rugged = glm::clamp((1.0f - e) * 0.5f, 0.0f, 1.0f);

        float offset = m_hSpline.eval(c) + m_pvSpline.eval(pv) * rugged * inland;
        float ridge = rg * 0.5f + 0.5f;
        float amp = 3.0f + 14.5f * rugged;
        offset += dl * amp + dh * amp * 0.25f;
        offset += ridge * 29.25f * rugged * inland;

        float k = m_kSpline.eval(e);
        float plains = glm::smoothstep(-0.05f, 0.25f, e) * (1.0f - glm::smoothstep(90.0f, 105.0f, offset));
        float cut = (1.0f - glm::smoothstep(0.02f, 0.08f, std::fabs(cn))) * plains * inland;
        float s = cut * 3.0f;
        float stepped = (std::floor(s) + glm::smoothstep(0.6f, 1.0f, glm::fract(s))) / 3.0f;
        float carveFloor = cut > 0.0f ? offset + 8.0f - 25.0f * stepped : static_cast<float>(kGenHeight);

        float shapeStrength = glm::clamp(0.6f - e, 0.2f, 0.7f);
        return { offset, carveFloor, rugged, k, shapeStrength };
    }
};
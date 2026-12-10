#pragma once
#include <FastNoise/FastNoise.h>
#include <glm/glm.hpp>
#include <algorithm>
#include <iostream>
#include <vector>
#include <cmath>

#include "chunk.h"
#include "block.h"

using Node = FastNoise::SmartNode<>;

class TerrainGenerator {
public:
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
        m_cont  = makeField(1274.5f, 4);
        m_eros  = makeField(984.0f, 4);
        m_weird = makeField(684.0f, 3);
        m_canyon = makeField(183.0f, 2);

        // Details:
        m_detailLo = makeField(275.0f, 4);
        m_detailHi = makeField(97.0f, 3); 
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

        float C[N], E[N], W[N], DL[N], DH[N], RG[N];

        float wx = (float)(chunk.coord.x * CHUNK_X);
        float wz = (float)(chunk.coord.y * CHUNK_Z);

        // Base for world:
        m_cont ->GenUniformGrid2D(C, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 1);
        m_eros ->GenUniformGrid2D(E, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 2);
        m_weird->GenUniformGrid2D(W, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 3);
        // Detail grids:
        m_detailLo->GenUniformGrid2D(DL, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 4);
        m_detailHi->GenUniformGrid2D(DH, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 5);
        m_ridge->GenUniformGrid2D(RG, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 6);

        // Canyon:  
        float CN[N];
        m_canyon->GenUniformGrid2D(CN, wx, wz, CHUNK_X, CHUNK_Z, 1.0f, 1.0f, m_seed + 7);

        m_shape->GenUniformGrid3D(n.data(), wx, 0.0f, wz, CHUNK_X, kGenHeight, CHUNK_Z, 1.0f, 1.0f, 1.0f, m_seed);

        for (int z = 0; z < CHUNK_Z; ++z)
        for (int x = 0; x < CHUNK_X; ++x) {
            int i = x + z * CHUNK_X;

            float pv = 1.0f - std::fabs(3.0f * std::fabs(W[i]) - 2.0f);
            float inland = glm::clamp((C[i] + 0.1f) / 0.4f, 0.0f, 1.0f);
            float rugged = glm::clamp((1.0f - E[i]) * 0.5f, 0.0f, 1.0f);

            float offset = m_hSpline.eval(C[i]) + m_pvSpline.eval(pv) * rugged * inland;
            float ridge = RG[i] * 0.5f + 0.5f; 

            // This steers the terrain's noisyness:
            float amp = 3.0f + 11.5f * rugged;
            offset += DL[i] * amp + DH[i] * amp * 0.25f;
            offset += ridge * 27.58f * rugged * inland;

            float k = m_kSpline.eval(E[i]);
            float canyon = (1.0f - glm::smoothstep(0.02f, 0.09f, std::fabs(CN[i]))) * inland;
            float floorY = 55.0f + DL[i] * 8.0f + DH[i] * 4.0f;

            float plains = glm::smoothstep(-0.05f, 0.25f, E[i]) * (1.0f - glm::smoothstep(90.0f, 105.0f, offset));
            float cut = (1.0f - glm::smoothstep(0.02f, 0.08f, std::fabs(CN[i]))) * plains * inland;
            float s = cut * 3.0f;
            float stepped = (std::floor(s) + glm::smoothstep(0.6f, 1.0f, glm::fract(s))) / 3.0f;
            float carveFloor = cut > 0.0f ? offset + 8.0f - 25.0f * stepped : (float)kGenHeight;
            
            int depth = 0;
            bool carved = false;
            for (int y = kGenHeight - 1; y >= 0; --y) {
                if (y == 0) { chunk.set(x, y, z, BlockType::Mantle); continue; }

                float noise = n[x + y * CHUNK_X + z * CHUNK_X * kGenHeight];
                float shapeStrength = glm::clamp(0.6f - E[i], 0.2f, 0.7f);
                float density = (offset - y) * k + noise * shapeStrength;

                if (density <= 0.0f || y > carveFloor) {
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
private:
// Spline definition for terrain control:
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
};
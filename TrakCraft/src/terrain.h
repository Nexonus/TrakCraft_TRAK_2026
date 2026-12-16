#pragma once
#include <FastNoise/FastNoise.h>
#include <glm/glm.hpp>
#include <algorithm>
#include <vector>
#include <cmath>

#include "chunk.h"
#include "block.h"
#include "terrain_config.h"
#include "write_npy.cpp"

using Node = FastNoise::SmartNode<>;

class TerrainGenerator {
public:
    const TerrainConfig& config() const { return m_cfg; }
    // Experimental:
    struct ColumnMetrics {
        float offset;
        float carveFloor;
        float rugged;
        float k;
        float shapeStrength;
        float pillarBoost = 0.0f;
    };

    static Node makeField(float scale, int octaves) {
        auto s = FastNoise::New<FastNoise::SuperSimplex>();
        s->SetScale(scale);
        auto f = FastNoise::New<FastNoise::FractalFBm>();
        f->SetSource(s);
        f->SetOctaveCount(octaves);
        return f;
    }

    explicit TerrainGenerator(int seed, const TerrainConfig& cfg = TerrainConfig{}): m_seed(seed), m_cfg(cfg) {
        m_cont = makeField(m_cfg.contScale, 4);
        m_eros = makeField(m_cfg.erosScale, 4);
        m_weird = makeField(m_cfg.weirdScale, 3);
        m_detailLo = makeField(m_cfg.detailLoScale, 4);
        m_detailHi = makeField(m_cfg.detailHiScale, 3);

        {
            auto s = FastNoise::New<FastNoise::Simplex>();
            s->SetScale(m_cfg.ridgeScale);
            auto r = FastNoise::New<FastNoise::FractalRidged>();
            r->SetSource(s);
            r->SetOctaveCount(4);
            m_ridge = r;

            auto canyonWarp = FastNoise::New<FastNoise::DomainWarpGradient>();
            canyonWarp->SetSource(makeField(m_cfg.canyonWarpScale, 2));
            canyonWarp->SetWarpAmplitude(m_cfg.canyonWarpAmp);
            canyonWarp->SetScale(150.0f);
            m_canyon = canyonWarp;
        }

        m_shape = buildShape();
        m_hSpline.pts  = m_cfg.hSpline;
        m_kSpline.pts  = m_cfg.kSpline;
        m_pvSpline.pts = m_cfg.pvSpline;
    }
    ChunkBlocks generate(glm::ivec2 coord) const {
        constexpr int N = CHUNK_X * CHUNK_Z;
        ChunkBlocks blocks(CHUNK_X * CHUNK_Y * CHUNK_Z, BlockType::Air);
        static thread_local std::vector<float> n(CHUNK_X * kGenHeight * CHUNK_Z);

        float C[N], E[N], W[N], DL[N], DH[N], RG[N], CN[N];

        float wx = static_cast<float>(coord.x * CHUNK_X);
        float wz = static_cast<float>(coord.y * CHUNK_Z);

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
                if (y == 0) { blocks[Chunk::index(x, y, z)] = BlockType::Mantle; continue; }

                float noise = n[x + y * CHUNK_X + z * CHUNK_X * kGenHeight];
                float density = (m.offset - static_cast<float>(y)) * m.k + noise * m.shapeStrength + m.pillarBoost;

                if (density <= 0.0f || static_cast<float>(y) > m.carveFloor) {
                    if (density > 0.0f) carved = true;
                    depth = 0;
                    continue;
                }
                BlockType b = blockFor(depth++);
                if (carved && canyon < 0.95f) b = BlockType::Dirt;
                blocks[Chunk::index(x, y, z)] = b;
            }
        }
        return blocks;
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
                            float density = (m.offset - static_cast<float>(y)) * m.k + noise * m.shapeStrength + m.pillarBoost;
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
    TerrainConfig m_cfg;
    
    int m_seed;
    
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

    ColumnMetrics computeColumnMetrics(float c, float e, float w, float dl, float dh, float rg, float cn) const {
        float pv     = 1.0f - std::fabs(3.0f * std::fabs(w) - 2.0f);
        float inland = glm::clamp((c + 0.1f) / 0.4f, 0.0f, 1.0f);
        float rugged = glm::clamp(((1.0f - e) * 0.5f) * m_cfg.ruggedGain, 0.0f, 1.0f);

        float ridge  = rg * 0.5f + 0.5f;
        float amp    = m_cfg.detailAmpBase + m_cfg.detailAmpRugged * rugged;
        float offset = m_hSpline.eval(c) + m_pvSpline.eval(pv) * rugged * inland;
        offset += dl * amp + dh * amp * 0.25f;
        offset += ridge * m_cfg.ridgeHeightScale * rugged * inland;

        // Erosion: talus rounding + gullies in rugged inland areas
        float gullyMask = glm::smoothstep(0.35f, 0.85f, rugged) * inland;
        float rill      = 1.0f - std::fabs(dh);
        offset -= ridge * m_cfg.erosionTalusStrength * rugged * 0.5f;
        offset -= rill * m_cfg.erosionGullyDepth * gullyMask * 0.35f;

        // Plateaus / terraced mesas
        if (m_cfg.mesaStrength > 0.0f) {
            float step  = std::max(1.0f, m_cfg.mesaStepHeight);
            float base  = std::floor(offset / step) * step;
            float frac  = (offset - base) / step;
            float edge  = glm::clamp(m_cfg.mesaBlendSharpness, 0.05f, 0.45f);
            float flatH = base + step * glm::smoothstep(edge, 1.0f - edge, frac);
            offset      = glm::mix(offset, flatH, glm::clamp(m_cfg.mesaStrength, 0.0f, 1.0f));
        }

        // Sinkholes: localized pits from weirdness + high-frequency detail
        float pillarBoost = 0.0f;
        float sinkholeDrop = 0.0f;
        if (m_cfg.sinkholeStrength > 0.0f) {
            float pitSignal = std::fabs(w + 0.3f * dh);
            float radius = std::max(0.01f, m_cfg.sinkholeRadius);
            float pitMask = (1.0f - glm::smoothstep(0.0f, radius, pitSignal)) * inland;
            sinkholeDrop = pitMask * m_cfg.sinkholeStrength;
            offset -= sinkholeDrop;
        }

        // Stone pillars: narrow high-ridge + high-detail spires
        if (m_cfg.pillarStrength > 0.0f) {
            float spireScore = ridge * 0.6f + glm::clamp(dh * 0.5f + 0.5f, 0.0f, 1.0f) * 0.4f;
            float threshold  = glm::clamp(0.92f - m_cfg.pillarStrength * 0.35f, 0.50f, 0.92f);
            float spireMask  = glm::smoothstep(threshold, 1.0f, spireScore) * glm::smoothstep(0.2f, 0.7f, rugged);
            offset += spireMask * (10.0f * m_cfg.pillarStrength);
            pillarBoost = spireMask * m_cfg.pillarDensityBoost;
        }

        float k = m_kSpline.eval(e);
        float plains = glm::smoothstep(-0.05f, 0.25f, e) * (1.0f - glm::smoothstep(90.0f, 105.0f, offset));
        float cut = (1.0f - glm::smoothstep(0.02f, 0.08f, std::fabs(cn))) * plains * inland;
        float s = cut * 3.0f;
        float stepped = (std::floor(s) + glm::smoothstep(0.6f, 1.0f, glm::fract(s))) / 3.0f;
        float carveFloor = cut > 0.0f ? offset + 8.0f - m_cfg.canyonCarveDepth * stepped : static_cast<float>(kGenHeight);
        if (sinkholeDrop > 0.5f) {
            carveFloor = std::min(carveFloor, offset + 6.0f);
        }
        float shapeStrength = glm::clamp(0.6f - e, m_cfg.shapeStrengthMin, m_cfg.shapeStrengthMax);
        return { offset, carveFloor, rugged, k, shapeStrength, pillarBoost };
    }
};

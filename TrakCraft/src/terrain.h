#pragma once
#include <FastNoise/FastNoise.h>
#include <glm/glm.hpp>
#include <algorithm>
#include <iostream>
#include <vector>

#include "chunk.h"
#include "block.h"

using Node = FastNoise::SmartNode<>;

class TerrainGenerator {
public:
    explicit TerrainGenerator(int seed) : m_seed(seed) {
        m_density = buildDensity();
    }
    void fill(Chunk& chunk) const{
        static thread_local std::vector<float> d(CHUNK_X * CHUNK_Y * CHUNK_Z);
        int wx = chunk.coord.x * CHUNK_X;
        int wz = chunk.coord.y * CHUNK_Z;
        m_density->GenUniformGrid3D(d.data(),(float)wx, 0.0f, (float)wz,CHUNK_X, CHUNK_Y, CHUNK_Z,1.0f, 1.0f, 1.0f,m_seed);

        auto at = [&](int x, int y, int z){
            return d[x+y * CHUNK_X + z * CHUNK_X * CHUNK_Y];
        };
        for (int z = 0; z < CHUNK_Z; ++z)
        for (int x = 0; x < CHUNK_X; ++x) {
            int depth = 0;
            for (int y = CHUNK_Y - 1; y >= 0; --y) {
                bool solid = at(x, y, z) > 0.0f;
                if (y == 0)  { chunk.set(x, y, z, BlockType::Mantle); continue; }
                if (!solid)  { chunk.set(x, y, z, BlockType::Air); depth = 0; continue; }
                chunk.set(x, y, z, blockFor(depth));
                ++depth;
            }
        }
    }
private:
    static constexpr float kFrequency = 1.0f;
    
    static BlockType blockFor(int depth){
        if (depth == 0) return BlockType::Grass;
        if (depth <= 3) return BlockType::Silt;
        return BlockType::Stone;
    }

    static Node buildDensity(){
        // Super simplex - generally we're recreating the web editor setup since the export didnt work out
        // https://auburn.github.io/fastnoise2nodeeditor/
        // Super Simplex - Chain A
        auto ss = FastNoise::New<FastNoise::SuperSimplex>();
        ss -> SetScale(825.0f);
        ss -> SetSeedOffset(0);
        ss -> SetOutputMin(-0.95f);
        ss -> SetOutputMax(0.985f);

        auto fbmSS = FastNoise::New<FastNoise::FractalFBm>();
        fbmSS -> SetSource(ss);
        fbmSS -> SetGain(0.55f);
        fbmSS -> SetWeightedStrength(1.0f);
        fbmSS -> SetOctaveCount(8);
        fbmSS -> SetLacunarity(2.5f);

        auto rotDomainSS = FastNoise::New<FastNoise::DomainRotatePlane>();
        rotDomainSS -> SetSource(fbmSS);
        rotDomainSS -> SetRotationType(FastNoise::PlaneRotationType::ImproveXZPlanes);

        auto axisScale = FastNoise::New<FastNoise::DomainAxisScale>();
        axisScale -> SetSource(rotDomainSS);
        axisScale -> SetScaling<FastNoise::Dim::X>(0.88f);

        auto gradient = FastNoise::New<FastNoise::Gradient>();
        gradient->SetMultiplier<FastNoise::Dim::Y>(-0.008f);
        gradient->SetOffset<FastNoise::Dim::Y>(0.512f);

        auto density = FastNoise::New<FastNoise::Subtract>();
        density -> SetLHS(gradient);
        density -> SetRHS(axisScale);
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

        auto finalNoise = FastNoise::New<FastNoise::Add>();
        finalNoise -> SetLHS(density);
        finalNoise -> SetRHS(smoothDetail);
        return finalNoise;
    }
    Node m_density;
    int m_seed;
};
#pragma once
#include <FastNoise/FastNoise.h>
#include <glm/glm.hpp>
#include <algorithm>
#include <iostream>

#include "chunk.h"
#include "block.h"

class TerrainGenerator {
public:
    explicit TerrainGenerator(int seed) : m_seed(seed) {
        auto simplex = FastNoise::New<FastNoise::Simplex>();

        m_base = FastNoise::New<FastNoise::FractalFBm>();    // big landforms
        m_base->SetSource(simplex);
        m_base->SetOctaveCount(3);

        m_detail = FastNoise::New<FastNoise::FractalFBm>();  // small bumps
        m_detail->SetSource(simplex);
        m_detail->SetOctaveCount(4);
    }

    void fill(Chunk& chunk) const {
        constexpr float baseFreq = 0.004f, detailFreq = 0.03f;
        float base[CHUNK_X * CHUNK_Z], detail[CHUNK_X * CHUNK_Z];

        float wx = (float)(chunk.coord.x * CHUNK_X);
        float wz = (float)(chunk.coord.y * CHUNK_Z);

        m_base->GenUniformGrid2D(base, wx * baseFreq, wz * baseFreq,
            CHUNK_X, CHUNK_Z, baseFreq, baseFreq, m_seed);
        m_detail->GenUniformGrid2D(detail, wx * detailFreq, wz * detailFreq,
            CHUNK_X, CHUNK_Z, detailFreq, detailFreq, m_seed + 1);

        for (int z = 0; z < CHUNK_Z; ++z)
        for (int x = 0; x < CHUNK_X; ++x) {
            int i = x + z * CHUNK_X;
            float h = 48.0f + base[i] * 50.0f + detail[i] * 8.0f;
            int height = glm::clamp((int)h, 1, CHUNK_Y - 1);
            for (int y = 0; y < CHUNK_Y; ++y)
                chunk.set(x, y, z, blockAt(y, height));
        }
    }

private:
    static BlockType blockAt(int y, int surface) {
        if (y == 0)           return BlockType::Mantle;
        if (y > surface)      return BlockType::Air;
        if (y == surface)     return BlockType::Grass;
        if (y >= surface - 3) return BlockType::Silt;
        return BlockType::Stone;
    }

    FastNoise::SmartNode<FastNoise::FractalFBm> m_base, m_detail;
    int m_seed;
};
#pragma once
#include <FastNoise/FastNoise.h>
#include <glm/glm.hpp>
#include <algorithm>
#include <iostream>
#include "chunk.h"

class TerrainGenerator{
    public:
        explicit TerrainGenerator(int seed): m_seed(seed){
            auto simplex = FastNoise::New<FastNoise::Simplex>();
            m_height = FastNoise::New<FastNoise::FractalFBm>();
            // Fractional Brownian Motion FBM for terrain gen.
            m_height->SetSource(simplex);
            m_height->SetOctaveCount(4); // Default settings for our noise gen.
        }
        void fill(Chunk& chunk) const {
            constexpr float freq = 0.02f;
            float noise[CHUNK_X * CHUNK_Z];

            m_height->GenUniformGrid2D(noise,
                chunk.coord.x * CHUNK_X * freq,
                chunk.coord.y * CHUNK_Z * freq,
                CHUNK_X, CHUNK_Z,
                freq, freq,
                m_seed);

            int minH = CHUNK_Y;
            int maxH = 0;

            for (int z = 0; z < CHUNK_Z; ++z) {
                for (int x = 0; x < CHUNK_X; ++x) {
                    int h = glm::clamp(24 + int(noise[x + z * CHUNK_X] * 16.0f), 1, CHUNK_Y - 1);
                    minH = std::min(minH, h);
                    maxH = std::max(maxH, h);

                    for (int y = 0; y < CHUNK_Y; ++y) {
                        chunk.set(x, y, z, blockAt(y, h));
                    }
                }
            }

            std::cout << "chunk " << chunk.coord.x << "," << chunk.coord.y
                    << " height " << minH << " to " << maxH << "\n";
        }
    private: // Setup for terrain gen, what blocks do we place at which height.
        static BlockType blockAt(int y, int surface){
            if (y==0) return BlockType::Mantle;
            if (y > surface) return BlockType::Air;
            if (y == surface) return BlockType::Grass;
            if (y >= surface - 3) return BlockType::Silt;
            return BlockType::Stone;
        }
    FastNoise::SmartNode<FastNoise::FractalFBm> m_height;
    int m_seed;
};
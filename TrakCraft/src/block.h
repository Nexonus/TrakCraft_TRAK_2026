#pragma once
#include <cstdint>

enum class BlockType: uint8_t{
    Air = 0,
    Dirt = 1,
    Grass = 2,
    Silt = 3,
    Stone = 4,
    Mantle = 5,
    Count
}; // Specify more blocks here instead of the chunk.h.

// Match the +X, -X, +Y, -Y, +Z, -Z order.
enum Dir : int { East = 0, West, Top, Bottom, South, North };

// Apply texture of id 0 to missing / null tex tiles here
constexpr int no_tex = 0;
constexpr int BLOCK_ATLAS_TILES = 16;
constexpr float BLOCK_ATLAS_INSET = 0.0005f;

struct BlockInfo{
    int tiles[6] = {no_tex,no_tex,no_tex,no_tex,no_tex,no_tex};
    bool solid = true;
    BlockInfo& all(int tile);   
    BlockInfo& set(const char* faces, int tile);
    BlockInfo& notSolid(){solid = false; return *this;}
};

const BlockInfo& blockInfo(BlockType t);

#include "block.h"
#include <cstddef>
#include <array>

BlockInfo& BlockInfo::all(int tile){
    for (int& t : tiles) t = tile;
    return *this;
}
BlockInfo& BlockInfo::set(const char* faces, int tile){
    for(const char* c = faces; *c; ++c){
        switch(*c){
            case 'E': tiles[East]   = tile; break;
            case 'W': tiles[West]   = tile; break;
            case 'T': tiles[Top]    = tile; break;
            case 'B': tiles[Bottom] = tile; break;
            case 'S': tiles[South]  = tile; break;
            case 'N': tiles[North]  = tile; break;
        }
    }
    return *this;
}

namespace{
    std::array<BlockInfo, (size_t)BlockType::Count> buildTable(){
        std::array<BlockInfo, (size_t)BlockType::Count> t{};
        auto at = [&](BlockType b) -> BlockInfo& {return t[(size_t)b];};
        at(BlockType::Air).notSolid();

        // 0 - Missing
        // 1 - Dirt
        // 2 - Cobble
        // 3 - Stone
        // 4 - Mantle
        // Add new textures...
        at(BlockType::Grass).all(2).set("T", 4).set("NSEW", 4); // At the moment 0 is missing_tex, apply it for test.
        at(BlockType::Silt).all(2);
        at(BlockType::Stone).all(3);
        at(BlockType::Mantle).all(4); // Set texture 4 to all sides (Mantle)
        
        return t;
    }
}
const BlockInfo& blockInfo(BlockType t){
    static const auto table = buildTable();
    return table[(size_t)t];
}
#pragma once
#include <cmath>
#include <glm/glm.hpp>
#include "block.h"

// yay raycast time
struct VoxelHit{
    bool hit=false;
    glm::ivec3 blockPos{0};
    glm::ivec3 normal{0};
}; // So far nothing is hit so it doesn't really have any normals or position.

template <typename GetBlockFn>
VoxelHit raycastBlocks(const glm::vec3& origin, const glm::vec3& direction, float maxDist, GetBlockFn& getBlock){
    VoxelHit result{};
    glm::vec3 d = glm::normalize(direction);
    if (glm::length(d) < 1e-6f) return result;

    int x = static_cast<int>(std::floor(origin.x));
    int y = static_cast<int>(std::floor(origin.y));
    int z = static_cast<int>(std::floor(origin.z));

    int stepX = (d.x > 0.0f) ? 1 : ((d.x < 0.0f) ? -1 : 0); // If we're looking towards positive X direction is 1, otherwise -1 if none apply it's 0.
    int stepY = (d.y > 0.0f) ? 1 : ((d.y < 0.0f) ? -1 : 0);
    int stepZ = (d.z > 0.0f) ? 1 : ((d.z < 0.0f) ? -1 : 0);

    constexpr float INF = 1e30f; // +Infinity
    
    float tDeltaX = (stepX != 0) ? std::abs(1.0f / d.x) : INF;
    float tDeltaY = (stepY != 0) ? std::abs(1.0f / d.y) : INF;
    float tDeltaZ = (stepZ != 0) ? std::abs(1.0f / d.z) : INF;

    float nextBoundaryX = (stepX > 0) ? (x + 1.0f) : static_cast<float>(x);
    float nextBoundaryY = (stepY > 0) ? (y + 1.0f) : static_cast<float>(y);
    float nextBoundaryZ = (stepZ > 0) ? (z + 1.0f) : static_cast<float>(z);

    float tMaxX = (stepX != 0) ? ((nextBoundaryX - origin.x) / d.x) :INF;
    float tMaxY = (stepY != 0) ? ((nextBoundaryY - origin.y) / d.y) :INF; // Looking into the infinite sky or a block at finite pos?
    float tMaxZ = (stepZ != 0) ? ((nextBoundaryZ - origin.z) / d.z) :INF;

    glm::ivec3 lastNormal{0};
    float dist = 0.0f;

    while (dist <= maxDist) {
        if (tMaxX < tMaxY){
            if (tMaxX < tMaxZ){
                dist = tMaxX;
                if (dist > maxDist) break;
                x += stepX;
                tMaxX += tDeltaX;
                lastNormal = {-stepX, 0,0};
            }
            else{
                dist = tMaxZ;
                if (dist > maxDist) break; // Break if we exceed maximum distance;
                z+= stepZ;
                tMaxZ += tDeltaZ;
                lastNormal = {0,0,-stepZ};
            }
        }
        else{
            if (tMaxY < tMaxZ){
                dist = tMaxY;
                if (dist > maxDist) break; // Okay here's the funny part-
                y += stepY;
                tMaxY += tDeltaY; // ... you can forget this part. Then the system hangs. Don't do that.
                lastNormal = {0, -stepY, 0};
            }
            else{
                dist = tMaxZ;
                if (dist > maxDist) break;
                z+= stepZ;
                tMaxZ += tDeltaZ;
                lastNormal = {0,0,-stepZ};
            }
        }

        BlockType b = getBlock(x,y,z);
        if (b != BlockType::Air && blockInfo(b).solid){
            result.hit = true; // If block is solid and not air we're getting a hit with raycast.
            result.blockPos = {x,y,z};
            result.normal = lastNormal;
            return result;
        }
    }
    return result;
}
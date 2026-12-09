#pragma once
#include <glm/glm.hpp>
#include "block.h"


struct Face{
    glm::ivec3 dir; //Direction
    glm::vec3 corners[4];
    float shade; // Replace with real lightning later on.
    int slot; // Texture slot (0 top, 1 side, 2 bottom)
};
const Face FACES[6] = {
    {{ 1, 0, 0}, {{1,0,1},{1,0,0},{1,1,0},{1,1,1}}, 0.8f, 1}, // +X
    {{-1, 0, 0}, {{0,0,0},{0,0,1},{0,1,1},{0,1,0}}, 0.8f, 1}, // -X
    {{ 0, 1, 0}, {{0,1,1},{1,1,1},{1,1,0},{0,1,0}}, 1.0f, 0}, // +Y
    {{ 0,-1, 0}, {{0,0,0},{1,0,0},{1,0,1},{0,0,1}}, 0.5f, 2}, // -Y
    {{ 0, 0, 1}, {{0,0,1},{1,0,1},{1,1,1},{0,1,1}}, 0.9f, 1}, // +Z
    {{ 0, 0,-1}, {{1,0,0},{0,0,0},{0,1,0},{1,1,0}}, 0.9f, 1}, // -Z
};
    const float LOCAL_UV[4][2] = {{0,0},{1,0},{1,1},{0,1}};
    // Create UV faces for directions ^

static_assert(East == 0 && West == 1 && Top == 2 && Bottom == 3 && South == 4 && North == 5, "Faces order must match enum Dir.");
#include "chunk.h"
#include <glm/gtc/matrix_transform.hpp>

namespace{
    struct Face{
        glm::ivec3 dir; //Direction
        glm::vec3 corners[4];
        float shade; // Replace with real lightning later on.
    };
    const Face FACES[6] = {
        {{ 1, 0, 0}, {{1,0,1},{1,0,0},{1,1,0},{1,1,1}}, 0.8f}, // +X
        {{-1, 0, 0}, {{0,0,0},{0,0,1},{0,1,1},{0,1,0}}, 0.8f}, // -X
        {{ 0, 1, 0}, {{0,1,1},{1,1,1},{1,1,0},{0,1,0}}, 1.0f}, // +Y
        {{ 0,-1, 0}, {{0,0,0},{1,0,0},{1,0,1},{0,0,1}}, 0.5f}, // -Y
        {{ 0, 0, 1}, {{0,0,1},{1,0,1},{1,1,1},{0,1,1}}, 0.9f}, // +Z
        {{ 0, 0,-1}, {{1,0,0},{0,0,0},{0,1,0},{1,1,0}}, 0.9f}, // -Z
    };

    glm::vec3 blockColor(BlockType t){
        switch(t){
            case BlockType::Grass: return {0.35f, 0.70f, 0.25f};
            case BlockType::Silt: return {0.45f, 0.30f, 0.15f};
            case BlockType::Stone: return {0.50f, 0.50f, 0.50f};
            case BlockType::Mantle: return {0.15f, 0.15f, 0.15f};
            default: return {1.0f, 0.0f, 1.0f};
        }
    }
}
Chunk::Chunk(glm::ivec2 c): coord(c), m_blocks(CHUNK_X * CHUNK_Y * CHUNK_Z, BlockType::Air){
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo); // EBO is an Element Buffer Object, how should we connect vertices from Vertex Buffer Object.
    glGenBuffers(1, &m_ebo); // We use it to avoid copying unnecessary vertices over and over again.
}
Chunk::~Chunk(){
    glDeleteBuffers(1, &m_vbo);
    glDeleteBuffers(1, &m_ebo);
    glDeleteVertexArrays(1, &m_vao);
}

BlockType Chunk::sample(int x, int y, int z)const{
    if(y < 0) return BlockType::Stone;
    if (y >= CHUNK_Y) return BlockType::Air;
    if (x >= CHUNK_X) return neighbor[0] ? neighbor[0]->get(x - CHUNK_X, y, z) : BlockType::Air;
    if (x < 0)        return neighbor[1] ? neighbor[1]->get(x + CHUNK_X, y, z) : BlockType::Air;
    if (z >= CHUNK_Z) return neighbor[2] ? neighbor[2]->get(x, y, z - CHUNK_Z) : BlockType::Air;
    if (z < 0)        return neighbor[3] ? neighbor[3]->get(x, y, z + CHUNK_Z) : BlockType::Air;
    return m_blocks[index(x, y, z)];
}

void Chunk::buildMesh(){
    std::vector<float> verts;
    std::vector<unsigned>indices;
    verts.reserve(1<<16);

    for(int y = 0; y< CHUNK_Y; ++y)
    for (int z = 0; z < CHUNK_Z; ++z)
    for (int x = 0; x < CHUNK_X; ++x)
    {
        BlockType t = get(x,y,z);
        if (t == BlockType::Air) continue;
        for (const Face& f : FACES){
            if (sample(x + f.dir.x, y + f.dir.y, z + f.dir.z) != BlockType::Air)
                continue;
            unsigned base = (unsigned)(verts.size() / 6);
            glm::vec3 col = blockColor(t) * f.shade;

            for (const glm::vec3& c : f.corners){
                verts.insert(
                    verts.end(),{x + c.x, y+c.y, z+c.z, col.r, col.g, col.b});
            }
            indices.insert(indices.end(),{base, base+1, base+2, base+2, base+3, base});
        }
    }
    m_indexCount = (GLsizei)indices.size();
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned), indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0); // Drawing position of vertices
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3*sizeof(float)));
    glBindVertexArray(0);
}

void Chunk::draw(const Shader& shader) const {
    glm::mat4 model = glm::translate(glm::mat4(1.0f),
        glm::vec3(coord.x * CHUNK_X, 0.0f, coord.y * CHUNK_Z));
    shader.setMat4("model", model);

    glBindVertexArray(m_vao);
    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}
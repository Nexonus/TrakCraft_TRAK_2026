#include "chunk.h"
#include "block.h"
#include "block_faces.h"
#include <glm/gtc/matrix_transform.hpp>

namespace{
    constexpr int ATLAS_TILES = 16;  
    // Ambient occlussion brightness for blocks:
    const float AO_BRIGHTNESS[4] = {0.45f, 0.65f, 0.82f, 1.0f};
    // We're getting rid of the initial blockColour for preview for a textureAtlas instead.
    // Moved namespace parts relevant to block to block_faces.h and block.cpp appropriately.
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
    m_vertexCount = 0;
    m_indexCount = 0;
    dirty = false;

    // [&] = capture parameters: x,y,z for lambda: return[...]
    auto solid = [this](int x, int y, int z) {
        if (y < 0) return false;
        return blockInfo(sample(x, y, z)).solid;
    };

    for(int y = 0; y< CHUNK_Y; ++y)
    for (int z = 0; z < CHUNK_Z; ++z)
    for (int x = 0; x < CHUNK_X; ++x)
    {
        BlockType t = get(x,y,z);
        if (t == BlockType::Air) continue;
        const BlockInfo& info = blockInfo(t);

        for (int fi = 0; fi < 6; ++fi) {
            const Face& f = FACES[fi];
            if (solid(x + f.dir.x, y + f.dir.y, z + f.dir.z)) continue;

            // Assign UV's from BlockInfo::tiles for this face direction:
            int tile = info.tiles[fi];
            const float s = 1.0f / ATLAS_TILES, eps = 0.0005f;
            float u0 = (tile % ATLAS_TILES) * s + eps;
            float v0 = (tile / ATLAS_TILES) * s + eps;
            float size = s - 2 * eps;

            // AO for corners:
            glm::ivec3 n = f.dir;
            int axis = n.x ? 0 : (n.y ? 1 : 2);
            int a = (axis + 1) % 3, b = (axis + 2) % 3;
            glm::ivec3 base = glm::ivec3(x, y, z) + n;

            int ao[4];
            for (int k = 0; k < 4; ++k) {
                int sa = f.corners[k][a] * 2 - 1;
                int sb = f.corners[k][b] * 2 - 1;
                glm::ivec3 pa = base; pa[a] += sa;
                glm::ivec3 pb = base; pb[b] += sb;
                glm::ivec3 pc = pa;   pc[b] += sb;
                bool s1 = solid(pa.x, pa.y, pa.z);
                bool s2 = solid(pb.x, pb.y, pb.z);
                bool cr = solid(pc.x, pc.y, pc.z);
                ao[k] = (s1 && s2) ? 0 : 3 - (s1 + s2 + cr);
            }

            unsigned first = (unsigned)(verts.size() / 6);
            for (int k = 0; k < 4; ++k) {
                float light = f.shade * AO_BRIGHTNESS[ao[k]];
                verts.insert(verts.end(), {
                    (float)(x + f.corners[k].x),
                    (float)(y + f.corners[k].y),
                    (float)(z + f.corners[k].z),
                    u0 + LOCAL_UV[k][0] * size,
                    v0 + (1.0f - LOCAL_UV[k][1]) * size,
                    light });
            }
            if (ao[0] + ao[2] >= ao[1] + ao[3])
                indices.insert(indices.end(), {first, first+1, first+2, first+2, first+3, first});
            else
                indices.insert(indices.end(), {first+1, first+2, first+3, first+3, first, first+1});
        }
    }

    m_indexCount = (GLsizei)indices.size();
    m_vertexCount = static_cast<uint64_t>(verts.size() / 6);
    m_indexCount  = static_cast<GLsizei>(indices.size());
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned), indices.data(), GL_STATIC_DRAW);

    const GLsizei stride = 6 * sizeof(float); // for striding bytes to pointers...
    glEnableVertexAttribArray(0); // Position:
    glVertexAttribPointer(0,3, GL_FLOAT, GL_FALSE, stride, (void*)0); // Drawing position of vertices
    glEnableVertexAttribArray(1); // UV:
    glVertexAttribPointer(1,2,GL_FLOAT, GL_FALSE, stride, (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2); // Light:
    glVertexAttribPointer(2,1,GL_FLOAT, GL_FALSE, stride, (void*)(5*sizeof(float)));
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
#include "chunk.h"
#include "block.h"
#include "block_faces.h"
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <glm/gtc/matrix_transform.hpp>

namespace{
    constexpr int ATLAS_TILES = 16;
    constexpr float ATLAS_INSET = 0.0005f;
    constexpr GLfloat AO_BRIGHTNESS[4] = {0.45f, 0.65f, 0.82f, 1.0f};
    constexpr GLint FACE_TEXTURE_UNIT = 1;
    constexpr GLubyte QUAD_INDICES[] = {0, 1, 2, 2, 3, 0};
    constexpr GLsizei QUAD_INDEX_COUNT = sizeof(QUAD_INDICES);
    static_assert(CHUNK_X <= 16 && CHUNK_Y <= 256 && CHUNK_Z <= 16);
    static_assert(ATLAS_TILES * ATLAS_TILES <= 256);
}

VertexPulling::VertexPulling(const Shader& shader) {
    GLint maxFaces = 0;
    glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &maxFaces);
    if (maxFaces <= 0) {
        throw std::runtime_error("Vertex pulling requires texture buffer support");
    }
    m_maxFaces = static_cast<std::size_t>(maxFaces);

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_ebo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(QUAD_INDICES), QUAD_INDICES, GL_STATIC_DRAW);
    glBindVertexArray(0);

    // Both mesh formats use the same corner order, UVs and lighting tables.
    GLfloat corners[6 * 4 * 3];
    GLfloat shade[6];
    for (int face = 0; face < 6; ++face) {
        shade[face] = FACES[face].shade;
        for (int corner = 0; corner < 4; ++corner) {
            const glm::vec3& offset = FACES[face].corners[corner];
            const int i = (face * 4 + corner) * 3;
            corners[i] = offset.x;
            corners[i + 1] = offset.y;
            corners[i + 2] = offset.z;
        }
    }
    shader.use();
    shader.setInt("faces", FACE_TEXTURE_UNIT);
    shader.setInt("atlasTiles", ATLAS_TILES);
    shader.setFloat("atlasInset", ATLAS_INSET);
    glUniform3fv(glGetUniformLocation(shader.id(), "faceCorners[0]"), 24, corners);
    glUniform1fv(glGetUniformLocation(shader.id(), "faceShade[0]"), 6, shade);
    glUniform1fv(glGetUniformLocation(shader.id(), "aoBrightness[0]"), 4, AO_BRIGHTNESS);
    glUniform2fv(glGetUniformLocation(shader.id(), "cornerUV[0]"), 4, &LOCAL_UV[0][0]);
}

VertexPulling::~VertexPulling() {
    glDeleteVertexArrays(1, &m_vao);
    glDeleteBuffers(1, &m_ebo);
}

Chunk::Chunk(glm::ivec2 c, const VertexPulling* vertexPulling)
    : Chunk(c, ChunkBlocks(CHUNK_X * CHUNK_Y * CHUNK_Z, BlockType::Air), vertexPulling) {}

Chunk::Chunk(glm::ivec2 c, ChunkBlocks blocks, const VertexPulling* vertexPulling)
    : coord(c), m_blocks(std::move(blocks)), m_vertexPulling(vertexPulling) {
    if (!m_vertexPulling) {
        glGenVertexArrays(1, &m_vao);
        glGenBuffers(1, &m_vbo);
        glGenBuffers(1, &m_ebo);
    }
}
Chunk::~Chunk(){
    if (m_vertexPulling) {
        trimFaceBuffers(0);
    } else {
        glDeleteBuffers(1, &m_vbo);
        glDeleteBuffers(1, &m_ebo);
        glDeleteVertexArrays(1, &m_vao);
    }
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
    std::vector<GLuint> indices;
    std::vector<PackedFace> faces;
    if (m_vertexPulling) {
        faces.reserve(m_faceCount);
    } else {
        verts.reserve(1 << 16);
    }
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

            const int tile = info.tiles[fi];
            const bool flip = ao[0] + ao[2] < ao[1] + ao[3];
            if (m_vertexPulling) {
                // Word 0: x (4), y (8), z (4), face (3), diagonal (1).
                const uint32_t geometry = uint32_t(x) | (uint32_t(y) << 4) |
                    (uint32_t(z) << 12) | (uint32_t(fi) << 16) | (uint32_t(flip) << 19);
                // Word 1: atlas tile (8), then AO for each corner (2 bits each).
                const uint32_t material = uint32_t(tile) | (uint32_t(ao[0]) << 8) |
                    (uint32_t(ao[1]) << 10) | (uint32_t(ao[2]) << 12) | (uint32_t(ao[3]) << 14);
                faces.push_back({geometry, material});
                continue;
            }

            const float scale = 1.0f / ATLAS_TILES;
            const float u0 = (tile % ATLAS_TILES) * scale + ATLAS_INSET;
            const float v0 = (tile / ATLAS_TILES) * scale + ATLAS_INSET;
            const float size = scale - 2 * ATLAS_INSET;
            const auto first = static_cast<GLuint>(verts.size() / 6);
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
            if (flip)
                indices.insert(indices.end(), {first+1, first+2, first+3, first+3, first, first+1});
            else
                indices.insert(indices.end(), {first, first+1, first+2, first+2, first+3, first});
        }
    }

    if (m_vertexPulling) {
        uploadFaces(faces);
        m_faceCount = faces.size();
        return;
    }

    m_faceCount = indices.size() / QUAD_INDEX_COUNT;
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);

    const GLsizei stride = 6 * sizeof(float); // for striding bytes to pointers...
    glEnableVertexAttribArray(0); // Position:
    glVertexAttribPointer(0,3, GL_FLOAT, GL_FALSE, stride, (void*)0); // Drawing position of vertices
    glEnableVertexAttribArray(1); // UV:
    glVertexAttribPointer(1,2,GL_FLOAT, GL_FALSE, stride, (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2); // Light:
    glVertexAttribPointer(2,1,GL_FLOAT, GL_FALSE, stride, (void*)(5*sizeof(float)));
    glBindVertexArray(0);
}

void Chunk::trimFaceBuffers(std::size_t count) {
    while (m_faceBuffers.size() > count) {
        const FaceBuffer& page = m_faceBuffers.back();
        glDeleteTextures(1, &page.texture);
        glDeleteBuffers(1, &page.buffer);
        m_faceBuffers.pop_back();
    }
}

void Chunk::uploadFaces(const std::vector<PackedFace>& faces) {
    static_assert(sizeof(PackedFace) == 8);
    const std::size_t maxFaces = m_vertexPulling->m_maxFaces;
    std::size_t pageIndex = 0;
    glActiveTexture(GL_TEXTURE0 + FACE_TEXTURE_UNIT);
    for (std::size_t first = 0; first < faces.size(); first += maxFaces, ++pageIndex) {
        const std::size_t count = std::min(maxFaces, faces.size() - first);
        if (pageIndex == m_faceBuffers.size()) {
            FaceBuffer& page = m_faceBuffers.emplace_back();
            glGenBuffers(1, &page.buffer);
            glGenTextures(1, &page.texture);
        }

        FaceBuffer& page = m_faceBuffers[pageIndex];
        glBindBuffer(GL_TEXTURE_BUFFER, page.buffer);
        glBufferData(GL_TEXTURE_BUFFER, count * sizeof(PackedFace), faces.data() + first, GL_STATIC_DRAW);
        glBindTexture(GL_TEXTURE_BUFFER, page.texture);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_RG32UI, page.buffer);
        page.faceCount = static_cast<GLsizei>(count);
    }
    trimFaceBuffers(pageIndex);
    glBindBuffer(GL_TEXTURE_BUFFER, 0);
    glBindTexture(GL_TEXTURE_BUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
}

void Chunk::draw(const Shader& shader) const {
    if (m_faceCount == 0) return;

    glm::mat4 model = glm::translate(glm::mat4(1.0f),
        glm::vec3(coord.x * CHUNK_X, 0.0f, coord.y * CHUNK_Z));
    shader.setMat4("model", model);

    if (m_vertexPulling) {
        glBindVertexArray(m_vertexPulling->m_vao);
        glActiveTexture(GL_TEXTURE0 + FACE_TEXTURE_UNIT);
        for (const FaceBuffer& page : m_faceBuffers) {
            glBindTexture(GL_TEXTURE_BUFFER, page.texture);
            glDrawElementsInstanced(GL_TRIANGLES, QUAD_INDEX_COUNT, GL_UNSIGNED_BYTE, nullptr, page.faceCount);
        }
        glActiveTexture(GL_TEXTURE0);
    } else {
        glBindVertexArray(m_vao);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(getIndexCount()), GL_UNSIGNED_INT, nullptr);
    }
    glBindVertexArray(0);
}

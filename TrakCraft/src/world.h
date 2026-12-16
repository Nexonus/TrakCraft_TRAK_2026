#pragma once
#include <unordered_map>
#include <memory>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include "chunk.h"
#include "terrain.h"
#include "shader.h"
#include "frustum.h"

// Renderer stats (only chunks that were actually drawn are counted):
struct RenderMeshStats {
    uint64_t faces = 0;
    uint64_t triangles = 0;
    uint64_t vertices = 0;
    uint64_t meshedChunks = 0; // chunks with a ready mesh
    uint64_t drawnChunks = 0;  // meshed chunks that passed frustum culling
};

class World {
public:
    const TerrainConfig& config() const { return m_gen.config(); } // Forward getter for debugging
    explicit World(int seed, const TerrainConfig& cfg = TerrainConfig{},
                   const VertexPulling* vertexPulling = nullptr)
        : m_gen(seed, cfg), m_vertexPulling(vertexPulling) {}

    Chunk* at(int cx, int cz) {
        auto it = m_chunks.find(key(cx, cz));
        return it == m_chunks.end() ? nullptr : it->second.get();
    }

    const Chunk* at(int cx, int cz) const {
        auto it = m_chunks.find(key(cx, cz));
        return it == m_chunks.end() ? nullptr : it->second.get();
    }

    void update(const glm::vec3& cam, int R) {
    int ccx = static_cast<int>(std::floor(cam.x / CHUNK_X));
    int ccz = static_cast<int>(std::floor(cam.z / CHUNK_Z));

    for (auto it = m_chunks.begin(); it != m_chunks.end();) {
        Chunk& c = *it->second;
        if (std::max(std::abs(c.coord.x - ccx), std::abs(c.coord.y - ccz)) > R + 2) {
            for (int i = 0; i < 4; ++i) {
                if (c.neighbor[i]) {
                    c.neighbor[i]->neighbor[i ^ 1] = nullptr;
                }
            }
            it = m_chunks.erase(it);
        } else {
            ++it;
        }
    }

    int maxGen = 8, maxMesh = 4;

    for (auto& [k, cPtr] : m_chunks) {
        Chunk* dirtyChunk = cPtr.get();
        if (dirtyChunk && dirtyChunk->dirty && maxMesh > 0) {
            dirtyChunk->buildMesh();
            dirtyChunk->meshed = true;
            dirtyChunk->dirty = false;
            --maxMesh;
        }
    }

    for (int d = 0; d <= R + 1; ++d) {
        for (int dz = -d; dz <= d; ++dz) {
            for (int dx = -d; dx <= d; ++dx) {
                if (std::max(std::abs(dx), std::abs(dz)) != d) continue;
                int cx = ccx + dx, cz = ccz + dz;
                Chunk* c = at(cx, cz);
                if (!c) {
                    if (maxGen <= 0) continue;
                    c = create(cx, cz);
                    --maxGen;
                }
                if (d <= R && !c->meshed && maxMesh > 0 &&
                    c->neighbor[0] && c->neighbor[1] &&
                    c->neighbor[2] && c->neighbor[3]) {
                    c->buildMesh();
                    c->meshed = true;
                    c->dirty = false;
                    --maxMesh;
                }
            }
        }
    }
}

    void markDirty(Chunk* c){
        if(c) c-> dirty = true;
    } // If the chunk was modified we're setting the flag to true.

    bool setBlock(int wx, int wy, int wz, BlockType type){
        if (wy < 0 || wy >= CHUNK_Y) return false;
        int cx = static_cast<int>(std::floor(static_cast<float>(wx) / CHUNK_X));
        int cz = static_cast<int>(std::floor(static_cast<float>(wz) / CHUNK_Z));

        Chunk* chunk = at(cx, cz);
        if (!chunk) return false;

        int lx = wx - cx * CHUNK_X;
        int lz = wz - cz * CHUNK_Z;
        if (lx < 0) lx += CHUNK_X;
        if (lz < 0) lz += CHUNK_Z;

        if (chunk -> get(lx, wy, lz) == type) return false;
        chunk -> set (lx, wy, lz, type);
        markDirty(chunk);

        // Check if we've modified a block...
        // On the left (-X)
        if (lx == 0 && chunk -> neighbor[1]) markDirty(chunk->neighbor[1]);
        // On the right (+X)
        if (lx == CHUNK_X - 1 && chunk -> neighbor[0]) markDirty(chunk -> neighbor[0]);
        // Behind us (-Z)
        if (lz == 0 && chunk -> neighbor[3]) markDirty(chunk->neighbor[3]);
        // In front of us (+Z)
        if (lz == CHUNK_Z - 1 && chunk -> neighbor[2]) markDirty(chunk->neighbor[2]);

        return true;
    }

    BlockType getBlock(int wx, int wy, int wz) const{
        if (wy < 0) return BlockType::Stone;
        if (wy >= CHUNK_Y) return BlockType::Air;
        int cx = static_cast<int>(std::floor(static_cast<float>(wx)/CHUNK_X));
        int cz = static_cast<int>(std::floor(static_cast<float>(wz)/CHUNK_Z));

        const Chunk* chunk = at(cx, cz);
        if (!chunk) return BlockType::Air;

        int lx = wx - cx * CHUNK_X;
        int lz = wz - cz * CHUNK_Z;
        if (lx < 0) lx += CHUNK_X;
        if (lz < 0) lz += CHUNK_Z;

        return chunk->get(lx,wy,lz);
    }

    void draw(const Shader& shader) const {
        for (const auto& [k, c] : m_chunks) {
            if (c->meshed) {
                c->draw(shader);
            }
        }
    }

    // Draws meshed chunks. With a frustum, chunks entirely outside the camera's view are skipped
    // (frustum culling); pass nullptr to draw all of them.
    void draw(const Shader& shader, RenderMeshStats& outStats, const Frustum* frustum = nullptr) const {
        outStats = {};
        for (const auto& [k, c] : m_chunks) {
            if (!c->meshed) continue;
            ++outStats.meshedChunks;

            if (frustum) {
                // The chunk's box in world space: the same offset as the model matrix in Chunk::draw().
                const glm::vec3 boxMin(c->coord.x * CHUNK_X, 0.0f, c->coord.y * CHUNK_Z);
                const glm::vec3 boxMax = boxMin + glm::vec3(CHUNK_X, CHUNK_Y, CHUNK_Z);
                if (!frustum->isBoxVisible(boxMin, boxMax)) continue;
            }

            c->draw(shader);
            ++outStats.drawnChunks;
            outStats.vertices  += c->getVertexCount();
            outStats.triangles += c->getTriangleCount();
            outStats.faces     += c->getFaceCount();
        }
    }
    void exportPatchFeaturesNpy(const std::string& path, int startChunkX, int startChunkZ, int numChunksX, int numChunksZ) const {
        m_gen.exportPatchFeaturesNpy(path, startChunkX, startChunkZ, numChunksX, numChunksZ);
    }

private:
    static int64_t key(int x, int z) {
        return (static_cast<int64_t>(x) << 32) ^ static_cast<uint32_t>(z);
    }

    Chunk* create(int cx, int cz) {
        auto chunk = std::make_unique<Chunk>(glm::ivec2{cx, cz}, m_vertexPulling);
        m_gen.fill(*chunk);
        Chunk* c = chunk.get();
        m_chunks[key(cx, cz)] = std::move(chunk);

        const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
        for (int i = 0; i < 4; ++i) {
            if (Chunk* n = at(cx + dx[i], cz + dz[i])) {
                c->neighbor[i] = n;
                n->neighbor[i ^ 1] = c;
            }
        }
        return c;
    }

    TerrainGenerator m_gen;
    const VertexPulling* m_vertexPulling;
    std::unordered_map<int64_t, std::unique_ptr<Chunk>> m_chunks;
};

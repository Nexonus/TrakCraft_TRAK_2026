#pragma once
#include <unordered_map>
#include <memory>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <array>
#include <chrono>
#include <utility>
#include <vector>
#include "chunk.h"
#include "chunk_generation.h"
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
    const TerrainConfig& config() const { return m_config; }
    explicit World(int seed, const TerrainConfig& cfg = TerrainConfig{},
                   const VertexPulling* vertexPulling = nullptr)
        : m_config(cfg), m_vertexPulling(vertexPulling), m_generation(seed, cfg) {
        m_candidates.reserve(ChunkGeneration::MaxPending);
    }

    Chunk* at(int cx, int cz) {
        auto it = m_chunks.find(key(cx, cz));
        return it == m_chunks.end() ? nullptr : it->second.get();
    }

    const Chunk* at(int cx, int cz) const {
        auto it = m_chunks.find(key(cx, cz));
        return it == m_chunks.end() ? nullptr : it->second.get();
    }

    void prepareSpawnArea(const glm::vec3& position) {
        const glm::ivec2 center = chunkPosition(position);
        m_generation.setWindow(center, 1);
        m_candidates.clear();
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                const glm::ivec2 coord = center + glm::ivec2(dx, dz);
                if (!at(coord.x, coord.y)) m_candidates.push_back(coord);
            }
        }
        m_generation.request(m_candidates);
        // The player can overlap several chunks at spawn. Wait for the local blocks before physics starts.
        for (std::size_t i = 0; i < m_candidates.size(); ++i) {
            create(m_generation.takeReady(true).value());
        }
    }

    void update(const glm::vec3& cam, int R) {
        const glm::ivec2 center = chunkPosition(cam);
        m_generation.setWindow(center, R + 1);

        for (auto it = m_chunks.begin(); it != m_chunks.end();) {
            Chunk& c = *it->second;
            if (std::max(std::abs(c.coord.x - center.x), std::abs(c.coord.y - center.y)) > R + 2) {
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

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1);
        for (int i = 0; i < 4 && std::chrono::steady_clock::now() < deadline; ++i) {
            auto ready = m_generation.takeReady();
            if (!ready) break;
            if (!at(ready->coord.x, ready->coord.y)) create(std::move(*ready));
        }

        std::array<Chunk*, 4> meshJobs{};
        std::size_t meshCount = 0;
        for (auto& [k, chunk] : m_chunks) {
            if (meshCount == meshJobs.size()) break;
            if (chunk->dirty) {
                meshJobs[meshCount++] = chunk.get();
            }
        }

        m_candidates.clear();
        for (int d = 0; d <= R + 1; ++d) {
            if (meshCount == meshJobs.size() && m_candidates.size() == ChunkGeneration::MaxPending) break;
            for (int dz = -d; dz <= d; ++dz) {
                for (int dx = -d; dx <= d; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dz)) != d) continue;
                    const glm::ivec2 coord = center + glm::ivec2(dx, dz);
                    Chunk* c = at(coord.x, coord.y);
                    if (!c) {
                        if (m_candidates.size() < ChunkGeneration::MaxPending) {
                            m_candidates.push_back(coord);
                        }
                    } else if (d <= R && !c->meshed && !c->dirty && meshCount < meshJobs.size() &&
                               c->neighbor[0] && c->neighbor[1] && c->neighbor[2] && c->neighbor[3]) {
                        meshJobs[meshCount++] = c;
                    }
                }
            }
        }
        m_generation.request(m_candidates);

        for (std::size_t i = 0; i < meshCount; ++i) {
            meshJobs[i]->buildMesh();
            meshJobs[i]->meshed = true;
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

    BlockType getBlock(int wx, int wy, int wz, BlockType unloaded = BlockType::Air) const{
        if (wy < 0) return BlockType::Stone;
        if (wy >= CHUNK_Y) return BlockType::Air;
        int cx = static_cast<int>(std::floor(static_cast<float>(wx)/CHUNK_X));
        int cz = static_cast<int>(std::floor(static_cast<float>(wz)/CHUNK_Z));

        const Chunk* chunk = at(cx, cz);
        if (!chunk) return unloaded;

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
private:
    static glm::ivec2 chunkPosition(const glm::vec3& position) {
        return {static_cast<int>(std::floor(position.x / CHUNK_X)),
                static_cast<int>(std::floor(position.z / CHUNK_Z))};
    }

    static std::uint64_t key(int x, int z) {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) |
            static_cast<std::uint32_t>(z);
    }

    void create(GeneratedChunk data) {
        const int cx = data.coord.x, cz = data.coord.y;
        auto chunk = std::make_unique<Chunk>(data.coord, std::move(data.blocks), m_vertexPulling);
        Chunk* c = chunk.get();
        m_chunks[key(cx, cz)] = std::move(chunk);

        const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
        for (int i = 0; i < 4; ++i) {
            if (Chunk* n = at(cx + dx[i], cz + dz[i])) {
                c->neighbor[i] = n;
                n->neighbor[i ^ 1] = c;
                if (n->meshed) markDirty(n);
            }
        }
    }

    TerrainConfig m_config;
    const VertexPulling* m_vertexPulling;
    std::unordered_map<std::uint64_t, std::unique_ptr<Chunk>> m_chunks;
    std::vector<glm::ivec2> m_candidates;
    ChunkGeneration m_generation;
};

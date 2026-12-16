#pragma once
#include <array>
#include <cstddef>
#include <vector>
#include <cstdint>
#include <glad/glad.h>
#include <glm/glm.hpp>

#include "shader.h"
#include "block.h"
// This is the setup for the chunk - We define a finite Y-height and we [do not] split the world into Y-chunks.
constexpr int CHUNK_X = 16, CHUNK_Y = 256, CHUNK_Z = 16;
using ChunkBlocks = std::vector<BlockType>;

class VertexPulling {
    public:
        explicit VertexPulling(const Shader& shader);
        ~VertexPulling();
        VertexPulling(const VertexPulling&) = delete;
        VertexPulling& operator=(const VertexPulling&) = delete;

    private:
        friend class Chunk;
        GLuint m_vao = 0, m_ebo = 0;
        std::size_t m_maxFaces = 0;
};

class Chunk{
    public:
        Chunk* neighbor[4] = {};
        bool meshed = false;
        bool dirty = false; // Was the chunk modified
        
        BlockType sample(int x, int y, int z) const;

        uint64_t getVertexCount() const { return m_faceCount * 4; }
        uint64_t getIndexCount() const { return m_faceCount * 6; }
        uint64_t getTriangleCount() const { return m_faceCount * 2; }
        uint64_t getFaceCount() const { return m_faceCount; }

        glm::ivec2 coord; 
        explicit Chunk(glm::ivec2 c, const VertexPulling* vertexPulling = nullptr);
        Chunk(glm::ivec2 c, ChunkBlocks blocks, const VertexPulling* vertexPulling = nullptr);
        ~Chunk();
        Chunk(const Chunk&) = delete;
        Chunk& operator=(const Chunk&) = delete;

        static constexpr int index(int x, int y, int z){
            return x + CHUNK_X * (z + CHUNK_Z * y);
        }
        static bool inBounds(int x, int y, int z){
            return x >= 0 && x < CHUNK_X && y >= 0 && y < CHUNK_Y && z >= 0 && z < CHUNK_Z;
        }
        BlockType get(int x, int y, int z) const{
            return inBounds(x,y,z) ? m_blocks[index(x,y,z)] : BlockType::Air;
        }
        void set(int x, int y, int z, BlockType t) {m_blocks[index(x,y,z)] = t;}
        void buildMesh();
        void draw(const Shader& shader) const;
    private:
        using PackedFace = std::array<uint32_t, 2>;
        struct FaceBuffer {
            GLuint buffer = 0, texture = 0;
            GLsizei faceCount = 0;
        };

        void uploadFaces(const std::vector<PackedFace>& faces);
        void trimFaceBuffers(std::size_t count);

        ChunkBlocks m_blocks;
        const VertexPulling* m_vertexPulling;
        std::vector<FaceBuffer> m_faceBuffers;
        GLuint m_vao = 0, m_vbo = 0, m_ebo = 0;
        uint64_t m_faceCount = 0;
};

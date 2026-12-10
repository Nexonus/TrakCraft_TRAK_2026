#pragma once
#include <vector>
#include <cstdint>
#include <glad/glad.h>
#include <glm/glm.hpp>

#include "shader.h"
#include "block.h"
// This is the setup for the chunk - We define a finite Y-height and we [do not] split the world into Y-chunks.
constexpr int CHUNK_X = 16, CHUNK_Y = 256, CHUNK_Z = 16;
class Chunk{
    public:
        Chunk* neighbor[4] = {};
        bool meshed = false;
        bool dirty = false; // Was the chunk modified
        
        BlockType sample(int x, int y, int z) const;

        uint64_t getVertexCount() const { return m_vertexCount; }
        uint64_t getIndexCount() const { return static_cast<uint64_t>(m_indexCount); }
        uint64_t getTriangleCount() const { return static_cast<uint64_t>(m_indexCount / 3); }
        uint64_t getFaceCount() const { return static_cast<uint64_t>(m_indexCount / 6); }

        glm::ivec2 coord; 
        explicit Chunk(glm::ivec2 c);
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
        uint64_t m_vertexCount = 0;
        std::vector<BlockType>m_blocks;
        GLuint m_vao = 0, m_vbo = 0, m_ebo = 0;
        GLsizei m_indexCount = 0;
};
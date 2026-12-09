#pragma once
#include <unordered_map>
#include <memory>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include "chunk.h"
#include "terrain.h"

class World{
    public:
        explicit World(int seed) : m_gen(seed){}
        
        void update(const glm::vec3& cam, int R){
            int ccx = (int)std::floor(cam.x / CHUNK_X);
            int ccz = (int)std::floor(cam.z / CHUNK_Z);
            // Zatrzymujemy renderowanie odległych chunków
            for (auto it = m_chunks.begin(); it != m_chunks.end();){
                Chunk& c = *it -> second;
                if(std::max(std::abs(c.coord.x - ccx), std::abs(c.coord.y - ccz)) > R + 2){
                    for (int i =0; i<4; ++i)
                    // Usuwanie wskaźnika z chunka, który nie będzie renderowany
                    // Jeśli chunk ma sąsiada a ten chcemy ukryć, usuwamy z niego wskaźnik, tak aby nie mazać po pamięci (otherwise przy usunięciu chunka mielibyśmy puste miejsce w pamięci.)
                        if (c.neighbor[i]) c.neighbor[i] -> neighbor[i^1] = nullptr; // ^ to XOR na bitach 
                        // so: dla chunków:
                        // 0 = +x, 1 = -x, 2 = +z, 3 = -z
                        // XOR daje przeciwny kierunek:
                        // 1 = +x, 0 = -x, 3 = +z, 2 = -z
                    it = m_chunks.erase(it);
                }else ++it;
            }
            int maxGen = 8, maxMesh = 4;
            for (int d=0; d<=R+1; ++d)
            for (int dz=-d; dz<=d; ++dz)
            for (int dx=-d; dx<=d; ++dx){
                if (std::max(std::abs(dx), std::abs(dz)) != d) continue;
                int cx = ccx + dx, cz = ccz + dz;
                Chunk* c = at(cx, cz);
                if (!c){
                    if(maxGen <= 0) continue;
                    c = create(cx, cz);
                    --maxGen;
                }
                if (d <= R && !c -> meshed && maxMesh > 0 &&
                    c->neighbor[0] && c->neighbor[1] &&
                    c->neighbor[2] && c->neighbor[3]){
                        c->buildMesh();
                        c->meshed = true;
                        --maxMesh;
                    }
            }
    }
        void draw(const Shader& shader) const{
            for(const auto& [k,c] : m_chunks)
                if (c->meshed) c->draw(shader);
        } // Unordered Map - rozpakowujemy każdą parę klucz i chunk
    
    private:
        static int64_t key(int x, int z){return ((int64_t)x<<32) ^ (uint32_t)z;}
        // -- Chunks:
        Chunk* at(int cx, int cz){
            auto it = m_chunks.find(key(cx,cz));
            return it == m_chunks.end() ? nullptr : it->second.get();
        }
        Chunk* create(int cx, int cz){
            auto chunk = std::make_unique<Chunk>(glm::ivec2{cx, cz});
            m_gen.fill(*chunk);
            Chunk* c = chunk.get();
            m_chunks[key(cx, cz)] = std::move(chunk);

            const int dx[4] = {1,-1,0,0}, dz[4] = {0,0,1,-1};
            for (int i=0; i<4; ++i)
                if (Chunk* n = at(cx + dx[i], cz + dz[i])){
                    c->neighbor[i] = n;
                    n->neighbor[i ^ 1] = c;
                }
            return c;
        }
        TerrainGenerator m_gen;
        std::unordered_map<int64_t, std::unique_ptr<Chunk>>m_chunks;
};
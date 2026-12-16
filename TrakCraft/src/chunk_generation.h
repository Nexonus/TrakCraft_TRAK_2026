#pragma once

#include <array>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include "terrain.h"

struct GeneratedChunk {
    glm::ivec2 coord;
    ChunkBlocks blocks;
};

class ChunkGeneration {
public:
    static constexpr std::size_t MaxPending = 16;

    ChunkGeneration(int seed, const TerrainConfig& config);
    ~ChunkGeneration();
    ChunkGeneration(const ChunkGeneration&) = delete;
    ChunkGeneration& operator=(const ChunkGeneration&) = delete;

    void setWindow(glm::ivec2 center, int radius);
    void request(const std::vector<glm::ivec2>& candidates);
    std::optional<GeneratedChunk> takeReady(bool wait = false);

private:
    static constexpr std::size_t WorkerCount = 2;
    static constexpr std::size_t MaxReady = 8;

    std::pair<int, int> priority(glm::ivec2 coord) const;
    void work(std::size_t worker);
    void stop();

    std::array<TerrainGenerator, WorkerCount> m_generators;
    std::mutex m_mutex;
    std::condition_variable m_changed;
    glm::ivec2 m_center{0};
    int m_radius = -1;
    std::vector<glm::ivec2> m_pending;
    std::array<std::optional<glm::ivec2>, WorkerCount> m_active{};
    std::vector<GeneratedChunk> m_ready;
    std::exception_ptr m_error;
    bool m_stopping = false;
    std::array<std::thread, WorkerCount> m_workers;
};

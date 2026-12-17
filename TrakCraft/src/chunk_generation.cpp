#include "chunk_generation.h"

#include <algorithm>
#include <cstdlib>

ChunkGeneration::ChunkGeneration(int seed, const TerrainConfig& config)
    : m_generators{TerrainGenerator(seed, config), TerrainGenerator(seed, config)} {
    m_pending.reserve(MaxPending);
    m_ready.reserve(MaxReady);
    try {
        for (std::size_t i = 0; i < m_workers.size(); ++i) {
            m_workers[i] = std::thread(&ChunkGeneration::work, this, i);
        }
    } catch (...) {
        stop();
        throw;
    }
}

ChunkGeneration::~ChunkGeneration() {
    stop();
}

void ChunkGeneration::stop() {
    {
        std::lock_guard lock(m_mutex);
        m_stopping = true;
    }
    m_changed.notify_all();
    for (auto& worker : m_workers) {
        if (worker.joinable()) worker.join();
    }
}

std::pair<int, int> ChunkGeneration::priority(glm::ivec2 coord) const {
    const int dx = std::abs(coord.x - m_center.x);
    const int dz = std::abs(coord.y - m_center.y);
    return {std::max(dx, dz), dx + dz};
}

void ChunkGeneration::setWindow(glm::ivec2 center, int radius) {
    std::lock_guard lock(m_mutex);
    if (m_center == center && m_radius == radius) return;

    m_center = center;
    m_radius = radius;
    m_pending.clear();
    m_ready.erase(std::remove_if(m_ready.begin(), m_ready.end(), [this](const GeneratedChunk& chunk) {
        return priority(chunk.coord).first > m_radius;
    }), m_ready.end());
}

void ChunkGeneration::request(const std::vector<glm::ivec2>& candidates) {
    {
        std::lock_guard lock(m_mutex);
        m_pending.clear();
        for (glm::ivec2 coord : candidates) {
            if (m_pending.size() == MaxPending) break;
            if (priority(coord).first > m_radius) continue;

            const auto running = std::find_if(m_active.begin(), m_active.end(), [coord](const auto& job) {
                return job && *job == coord;
            });
            const auto ready = std::find_if(m_ready.begin(), m_ready.end(), [coord](const GeneratedChunk& chunk) {
                return chunk.coord == coord;
            });
            if (running == m_active.end() && ready == m_ready.end()) {
                m_pending.push_back(coord);
            }
        }
        std::sort(m_pending.begin(), m_pending.end(), [this](glm::ivec2 a, glm::ivec2 b) {
            return priority(a) > priority(b);
        });
        if (m_pending.empty()) return;
    }
    m_changed.notify_all();
}

std::optional<GeneratedChunk> ChunkGeneration::takeReady(bool wait) {
    std::unique_lock lock(m_mutex);
    if (wait) {
        m_changed.wait(lock, [this] { return m_stopping || !m_ready.empty(); });
    }
    if (m_error) std::rethrow_exception(m_error);
    if (m_ready.empty()) return std::nullopt;

    const auto nearest = std::min_element(m_ready.begin(), m_ready.end(),
        [this](const GeneratedChunk& a, const GeneratedChunk& b) {
            return priority(a.coord) < priority(b.coord);
        });
    GeneratedChunk result = std::move(*nearest);
    m_ready.erase(nearest);
    lock.unlock();
    m_changed.notify_all();
    return result;
}

void ChunkGeneration::work(std::size_t worker) {
    try {
        for (;;) {
            glm::ivec2 coord;
            {
                std::unique_lock lock(m_mutex);
                m_changed.wait(lock, [this] {
                    if (m_stopping) return true;
                    if (m_pending.empty()) return false;
                    const auto active = std::count_if(m_active.begin(), m_active.end(),
                        [](const auto& job) { return job.has_value(); });
                    return m_ready.size() + active < MaxReady;
                });
                if (m_stopping) return;
                coord = m_pending.back();
                m_pending.pop_back();
                m_active[worker] = coord;
            }

            auto blocks = m_generators[worker].generate(coord);
            {
                std::lock_guard lock(m_mutex);
                m_active[worker].reset();
                if (m_stopping) return;
                if (priority(coord).first <= m_radius) {
                    m_ready.push_back({coord, std::move(blocks)});
                }
            }
            m_changed.notify_all();
        }
    } catch (...) {
        {
            std::lock_guard lock(m_mutex);
            if (!m_error) m_error = std::current_exception();
            m_stopping = true;
        }
        m_changed.notify_all();
    }
}

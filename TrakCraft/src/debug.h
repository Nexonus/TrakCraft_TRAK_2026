#pragma once
#include <glm/glm.hpp>
#include <cstdint>
#include <cstdio>
#include <string>

#include "framerate.h"

struct DebugStats {
    bool enabled = false;

    float fps = 0.0f;
    float tps = 0.0f;

    uint64_t triangles = 0;
    uint64_t faces = 0;
    uint64_t vertices = 0;

    glm::vec3 pos{0.0f};

    void toggle() {
        enabled = !enabled;
    }

    std::string formatOverlay() const {
        char buf[256];
        std::snprintf(
            buf,
            sizeof(buf),
            "FPS: %.1f | TPS: %.1f\n"
            "XYZ: %.2f / %.2f / %.2f\n"
            "Tris: %llu | Faces: %llu | Verts: %llu",
            fps,
            tps,
            pos.x, pos.y, pos.z,
            static_cast<unsigned long long>(triangles),
            static_cast<unsigned long long>(faces),
            static_cast<unsigned long long>(vertices)
        );
        return std::string(buf);
    }
};
#pragma once
#include <glm/glm.hpp>

// Frustum culling: the 6 planes of the camera's view volume (the "frustum"),
// extracted from projection * view with the Gribb & Hartmann method.
// A point p is inside a plane (a, b, c, d) when a*p.x + b*p.y + c*p.z + d >= 0.
struct Frustum {
    glm::vec4 planes[6];

    // Rebuild the planes from the current camera. Call once per frame, before drawing.
    void update(const glm::mat4& viewProj) {
        // GLM stores matrices column by column (m[column][row]), but the planes are sums
        // and differences of the matrix ROWS, so the rows have to be assembled by hand.
        auto row = [&viewProj](int r) {
            return glm::vec4(viewProj[0][r], viewProj[1][r], viewProj[2][r], viewProj[3][r]);
        };
        planes[0] = row(3) + row(0); // left
        planes[1] = row(3) - row(0); // right
        planes[2] = row(3) + row(1); // bottom
        planes[3] = row(3) - row(1); // top
        planes[4] = row(3) + row(2); // near (OpenGL clip space: -w <= z <= w)
        planes[5] = row(3) - row(2); // far
    }

    // Is the axis-aligned box [mn, mx] at least partly inside the frustum?
    // For each plane we take the box corner that lies furthest along the plane's normal
    // (the "positive vertex"). If even that corner is behind the plane, the whole box is outside.
    // The test never rejects a visible box; near the frustum's edges it may keep a few hidden ones.
    bool isBoxVisible(const glm::vec3& mn, const glm::vec3& mx) const {
        for (const glm::vec4& p : planes) {
            const glm::vec3 v(p.x >= 0.0f ? mx.x : mn.x,
                              p.y >= 0.0f ? mx.y : mn.y,
                              p.z >= 0.0f ? mx.z : mn.z);
            if (p.x * v.x + p.y * v.y + p.z * v.z + p.w < 0.0f) return false;
        }
        return true;
    }
};

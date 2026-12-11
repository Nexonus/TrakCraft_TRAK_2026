#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <functional>

#include "camera.h"
#include "block.h"

class Player {
public:
    using GetBlockFn = std::function<BlockType(int, int, int)>;

    Camera camera;

    glm::vec3 pos{0.0f, 80.0f, 0.0f};
    glm::vec3 vel{0.0f, 0.0f, 0.0f};

    float speed = 7.65f;
    float runSpeedMultiplier = 1.45f;
    float gravity = 29.0f;
    float jumpSpeed = 10.5f;
    float eyeHeight = 1.60f;
    float radius = 0.35f;
    float height = 1.82f;

    bool noclip = false;

    bool flyMode = false;
    float flySpeed = 50.0f;
    float flyAccel = 300.0f;
    float flyFriction = 10.0f;

    float groundFriction = 12.0f;
    float airFriction = 1.5f;
    float runFrictionScale = 0.5f;
    float groundAccel = 60.0f;
    float airAccel = 18.0f;

    bool onGround = false;

    Player() {
        syncCamera();
    }

    void look(float dx, float dy) {
        camera.processMouse(dx, dy);
    }

    void update(
        float dt,
        bool fwd,
        bool back,
        bool left,
        bool right,
        bool jump,
        bool descend,
        bool run,
        const GetBlockFn& getBlock
    ) {
        glm::vec3 fFlat(camera.front.x, 0.0f, camera.front.z);
        glm::vec3 rFlat(camera.right.x, 0.0f, camera.right.z);
        glm::vec3 f = glm::length(fFlat) > 1e-5f ? glm::normalize(fFlat) : glm::vec3(0.0f, 0.0f, -1.0f);
        glm::vec3 r = glm::length(rFlat) > 1e-5f ? glm::normalize(rFlat) : glm::vec3(1.0f, 0.0f, 0.0f);

        glm::vec3 wishDir(0.0f);
        if (fwd)   wishDir += f;
        if (back)  wishDir -= f;
        if (right) wishDir += r;
        if (left)  wishDir -= r;
        if (glm::length(wishDir) > 0.0f) wishDir = glm::normalize(wishDir);

        applyHorizontalFrictionAndAccel(wishDir, run, dt);

        if (flyMode) {
            float vy = 0.0f;
            if (jump)    vy += flySpeed;
            if (descend) vy -= flySpeed;
            vel.y = vy;

            pos.x += vel.x * dt;
            if (!noclip && hitsBlock(pos, getBlock)) { pos.x -= vel.x * dt; vel.x = 0.0f; }

            pos.z += vel.z * dt;
            if (!noclip && hitsBlock(pos, getBlock)) { pos.z -= vel.z * dt; vel.z = 0.0f; }

            pos.y += vel.y * dt;
            if (!noclip && hitsBlock(pos, getBlock)) { pos.y -= vel.y * dt; vel.y = 0.0f; }
            onGround = false;
        } else {
            if (jump && onGround) {
                vel.y = jumpSpeed;
                onGround = false;
            }
            vel.y -= gravity * dt;

            pos.x += vel.x * dt;
            if (!noclip && hitsBlock(pos, getBlock)) { pos.x -= vel.x * dt; vel.x = 0.0f; }

            pos.z += vel.z * dt;
            if (!noclip && hitsBlock(pos, getBlock)) { pos.z -= vel.z * dt; vel.z = 0.0f; }

            onGround = false;
            pos.y += vel.y * dt;
            if (!noclip && hitsBlock(pos, getBlock)) {
                if (vel.y < 0.0f) onGround = true;
                pos.y -= vel.y * dt;
                vel.y = 0.0f;
            }
        }

        syncCamera();
    }

    void syncCamera() {
        camera.cameraPos = pos + glm::vec3(0.0f, eyeHeight, 0.0f);
    }

private:
    void applyHorizontalFrictionAndAccel(const glm::vec3& wishDir, bool run, float dt) {
        float baseFriction = onGround ? groundFriction : airFriction;
        float friction = flyMode ? flyFriction : (run ? (baseFriction * runFrictionScale) : baseFriction);
        float accel = flyMode ? flyAccel : (onGround ? groundAccel : airAccel);
        float targetMaxSpeed = flyMode ? flySpeed : (run ? (speed * runSpeedMultiplier) : speed);

        float horizSpeed = std::sqrt(vel.x * vel.x + vel.z * vel.z);
        if (horizSpeed > 1e-5f) {
            float drop = horizSpeed * friction * dt;
            float newSpeed = std::max(horizSpeed - drop, 0.0f);
            float scale = newSpeed / horizSpeed;
            vel.x *= scale;
            vel.z *= scale;
        }

        float wishSpeed = glm::length(wishDir) > 0.0f ? targetMaxSpeed : 0.0f;
        if (wishSpeed > 0.0f) {
            float currentWishSpeed = vel.x * wishDir.x + vel.z * wishDir.z;
            float addSpeed = wishSpeed - currentWishSpeed;
            if (addSpeed > 0.0f) {
                float accelSpeed = std::min(accel * dt, addSpeed);
                vel.x += accelSpeed * wishDir.x;
                vel.z += accelSpeed * wishDir.z;
            }
        }
    }

    bool hitsBlock(const glm::vec3& p, const GetBlockFn& getBlock) const {
        if (!getBlock) return false;
        int minX = (int)std::floor(p.x - radius);
        int maxX = (int)std::floor(p.x + radius);
        int minY = (int)std::floor(p.y);
        int maxY = (int)std::floor(p.y + height - 0.001f);
        int minZ = (int)std::floor(p.z - radius);
        int maxZ = (int)std::floor(p.z + radius);

        for (int z = minZ; z <= maxZ; ++z)
        for (int y = minY; y <= maxY; ++y)
        for (int x = minX; x <= maxX; ++x) {
            if (getBlock(x, y, z) != BlockType::Air) return true;
        }
        return false;
    }
};
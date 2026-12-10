#pragma once
#include <cstdint>

struct Framerate {
    double accumTime = 0.0;
    uint32_t count = 0;
    float rate = 0.0f;

    void tick(double dt) {
        ++count;
        accumTime += dt;
        if (accumTime >= 0.5) {
            rate = static_cast<float>(count / accumTime);
            count = 0;
            accumTime = 0.0;
        }
    }
};
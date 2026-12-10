#pragma once
#include <string>

struct CarverConfig{
    bool enableCaves = true;
    float frequency = 0.05f;
    float threshold = 0.45f;
    int minY = 15;
    int maxY = 65;
    float squash = 1.25f;
    int minLength = 32;
    int maxLength = 128;
    float branching = 0.85f;
    // Load config from config/carvers.toml
    static CaveConfig loadFromFile(const std::string& path);
};
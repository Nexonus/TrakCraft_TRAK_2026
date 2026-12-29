#pragma once

#include <glad/glad.h>
#include "block.h"

class Hotbar {
public:
    BlockType selectedBlock() const;
    void updateSelection(bool chatOpen);
    float draw(GLuint atlas) const;

private:
    int m_selected = 0;
    float m_wheelRemainder = 0.0f;
};

#include "hotbar.h"
#include "imgui.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {
struct Slot {
    BlockType block;
    const char* label;
};

constexpr int SLOT_COUNT = 9;
constexpr std::array<Slot, SLOT_COUNT> SLOTS{{
    {BlockType::Stone, "Stone"},
    {BlockType::Dirt, "Dirt"},
    {BlockType::Grass, "Grass"},
    {BlockType::Silt, "Silt"},
    {BlockType::Mantle, "Mantle"},
    {BlockType::Air, "Empty slot"},
    {BlockType::Air, "Empty slot"},
    {BlockType::Air, "Empty slot"},
    {BlockType::Air, "Empty slot"},
}};
}

BlockType Hotbar::selectedBlock() const {
    return SLOTS[m_selected].block;
}

void Hotbar::updateSelection(bool chatOpen) {
    const ImGuiIO& io = ImGui::GetIO();
    if (chatOpen || io.WantCaptureMouse) {
        m_wheelRemainder = 0.0f;
    } else if (io.MouseWheel != 0.0f) {
        m_wheelRemainder += io.MouseWheel;
        const float steps = std::trunc(m_wheelRemainder);
        m_wheelRemainder -= steps;
        const int offset = static_cast<int>(std::fmod(steps, SLOT_COUNT));
        m_selected = (m_selected + SLOT_COUNT - offset) % SLOT_COUNT;
    }

    if (chatOpen || io.WantCaptureKeyboard || io.WantTextInput) return;

    for (int i = 0; i < SLOT_COUNT; ++i) {
        const auto digit = static_cast<ImGuiKey>(ImGuiKey_1 + i);
        const auto keypad = static_cast<ImGuiKey>(ImGuiKey_Keypad1 + i);
        if (ImGui::IsKeyPressed(digit, false) || ImGui::IsKeyPressed(keypad, false)) {
            m_selected = i;
            m_wheelRemainder = 0.0f;
            break;
        }
    }
}

float Hotbar::draw(GLuint atlas) const {
    constexpr float tileSpan = 1.0f / BLOCK_ATLAS_TILES;
    constexpr float baseSlotSize = 46.0f;
    constexpr float baseGap = 4.0f;
    constexpr float basePadding = 6.0f;
    constexpr float baseWidth = SLOT_COUNT * baseSlotSize + (SLOT_COUNT - 1) * baseGap + 2.0f * basePadding;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float scale = std::min({1.0f, (viewport->WorkSize.x - 16.0f) / baseWidth,
                                  viewport->WorkSize.y / 180.0f});
    if (scale <= 0.0f) return 0.0f;

    const float slotSize = baseSlotSize * scale;
    const float gap = baseGap * scale;
    const float padding = basePadding * scale;
    const float width = baseWidth * scale;
    const float center = viewport->WorkPos.x + viewport->WorkSize.x * 0.5f;
    const float bottom = viewport->WorkPos.y + viewport->WorkSize.y - 18.0f * scale;
    const ImVec2 trayMin(center - width * 0.5f, bottom - slotSize - 2.0f * padding);
    const ImVec2 trayMax(center + width * 0.5f, bottom);

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont();
    const float fontSize = ImGui::GetFontSize() * scale;
    draw->AddRectFilled(trayMin, trayMax, IM_COL32(13, 19, 24, 232), 9.0f * scale);
    draw->AddRect(trayMin, trayMax, IM_COL32(146, 161, 168, 130), 9.0f * scale);

    for (int i = 0; i < SLOT_COUNT; ++i) {
        const bool selected = i == m_selected;
        const ImVec2 min(trayMin.x + padding + i * (slotSize + gap), trayMin.y + padding);
        const ImVec2 max(min.x + slotSize, min.y + slotSize);
        draw->AddRectFilled(min, max, selected ? IM_COL32(85, 67, 39, 255)
                                               : IM_COL32(37, 46, 52, 255), 5.0f * scale);
        draw->AddRect(min, max, selected ? IM_COL32(255, 207, 123, 255)
                                         : IM_COL32(88, 104, 113, 220), 5.0f * scale,
                      selected ? 2.0f * scale : scale);

        if (atlas && SLOTS[i].block != BlockType::Air) {
            const int tile = blockInfo(SLOTS[i].block).tiles[Top];
            const float u = (tile % BLOCK_ATLAS_TILES) * tileSpan;
            const float v = (tile / BLOCK_ATLAS_TILES) * tileSpan;
            draw->AddImage(static_cast<ImTextureID>(atlas),
                ImVec2(min.x + 12.0f * scale, min.y + 12.0f * scale),
                ImVec2(min.x + 38.0f * scale, min.y + 38.0f * scale),
                ImVec2(u + BLOCK_ATLAS_INSET, v + BLOCK_ATLAS_INSET),
                ImVec2(u + tileSpan - BLOCK_ATLAS_INSET, v + tileSpan - BLOCK_ATLAS_INSET));
        }

        const char number[] = {static_cast<char>('1' + i), '\0'};
        draw->AddText(font, fontSize * 0.85f, ImVec2(min.x + 5.0f * scale, min.y + 4.0f * scale),
                      selected ? IM_COL32(255, 226, 172, 255) : IM_COL32(181, 195, 205, 255), number);
    }

    const char* label = SLOTS[m_selected].label;
    const float labelWidth = ImGui::CalcTextSize(label).x * scale;
    const float labelTop = trayMin.y - fontSize - 13.0f * scale;
    draw->AddRectFilled(ImVec2(center - labelWidth * 0.5f - 9.0f * scale, labelTop - 3.0f * scale),
                        ImVec2(center + labelWidth * 0.5f + 9.0f * scale, labelTop + fontSize + 3.0f * scale),
                        IM_COL32(13, 19, 24, 232), 5.0f * scale);
    draw->AddText(font, fontSize, ImVec2(center - labelWidth * 0.5f, labelTop),
                  IM_COL32(255, 239, 211, 255), label);
    return viewport->WorkPos.y + viewport->WorkSize.y - labelTop + 3.0f * scale;
}

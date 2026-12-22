#pragma once
#include <imgui.h>

namespace ui {
constexpr ImU32 rgb(unsigned hex) {
    return IM_COL32((hex >> 16) & 255, (hex >> 8) & 255, hex & 255, 255);
}
inline constexpr ImU32 kApp = rgb(0x0E141B), kPanel = rgb(0x151E28), kRaised = rgb(0x1F2B38);
inline constexpr ImU32 kGrid = rgb(0x18222D), kBorder = rgb(0x2A3847);
inline constexpr ImU32 kText = rgb(0xE6EDF3), kDim = rgb(0x8B9BAC);
extern const ImU32 kRoad, kPath;
inline constexpr ImU32 kCongested = rgb(0xF2A93B), kJam = rgb(0xF26B3A), kBlocked = rgb(0xFF3B5C);
inline constexpr ImU32 kNode = rgb(0x9FB0C2), kUnit = rgb(0xFFFFFF), kIncident = rgb(0xFF5D8F);
inline constexpr ImU32 kDijVisited = rgb(0x6B5BD2), kDijFrontier = rgb(0xB4A9FF);
inline constexpr ImU32 kAStarVisited = rgb(0x1F8FB0), kAStarFrontier = rgb(0x7FE3F5);
inline constexpr ImU32 kManPath = rgb(0xC77DBB);

inline ImVec4 color(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
inline float scale = 1.0f;
inline ImFont* numbers = nullptr;
inline ImFont* heading = nullptr;
void applyTheme();
void configureTheme(float dpi);
}

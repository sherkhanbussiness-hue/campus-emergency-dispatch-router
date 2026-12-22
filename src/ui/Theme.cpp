#include "Theme.h"
#include <fstream>

namespace ui {
constexpr ImU32 kRoad = IM_COL32(0x4A, 0x5A, 0x6C, 0xFF);
constexpr ImU32 kPath = IM_COL32(0xB8, 0xF3, 0x4A, 0xFF);

void applyTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 2.0f;
    s.FrameRounding  = 3.0f;
    s.Colors[ImGuiCol_WindowBg] = ImVec4(0.082f, 0.118f, 0.157f, 1.0f);
    s.Colors[ImGuiCol_FrameBg]  = ImVec4(0.122f, 0.169f, 0.220f, 1.0f);
    s.Colors[ImGuiCol_Button]   = ImVec4(0.122f, 0.169f, 0.220f, 1.0f);
    s.Colors[ImGuiCol_Text]     = ImVec4(0.902f, 0.929f, 0.953f, 1.0f);
}

void configureTheme(float dpi) {
    scale = dpi;
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle{};
    applyTheme();
    s.WindowPadding = ImVec2(14, 12);
    s.FramePadding = ImVec2(8, 5);
    s.ItemSpacing = ImVec2(8, 6);
    s.CellPadding = ImVec2(4, 3);
    s.ScrollbarSize = 11.0f;
    s.GrabRounding = 3.0f;
    s.PopupRounding = 5.0f;
    s.DockingSeparatorSize = 2.0f;
    s.ScaleAllSizes(scale);
    auto* c = s.Colors;
    c[ImGuiCol_WindowBg] = c[ImGuiCol_PopupBg] = c[ImGuiCol_MenuBarBg] = color(kPanel);
    c[ImGuiCol_ChildBg] = c[ImGuiCol_DockingEmptyBg] = color(kApp);
    c[ImGuiCol_Text] = color(kText);
    c[ImGuiCol_TextDisabled] = color(kDim);
    c[ImGuiCol_Border] = c[ImGuiCol_Separator] = color(kBorder);
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = color(kPanel);
    c[ImGuiCol_Header] = c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = color(kRaised);
    c[ImGuiCol_TableHeaderBg] = c[ImGuiCol_Tab] = color(kRaised);
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_FrameBgHovered] = color(kBorder);
    c[ImGuiCol_FrameBgActive] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_ButtonActive] = color(kAStarVisited);
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = color(kAStarFrontier);
    c[ImGuiCol_SliderGrabActive] = color(kPath);

    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    auto font = [&](const char* path, float px, ImFont* fallback) {
        if (std::ifstream(path, std::ios::binary)) {
            if (auto* f = io.Fonts->AddFontFromFileTTF(path, px * scale)) return f;
        }
        if (fallback) return fallback;
        ImFontConfig config;
        config.SizePixels = px * scale;
        return io.Fonts->AddFontDefault(&config);
    };
    io.FontDefault = font("C:\\Windows\\Fonts\\segoeui.ttf", 17, nullptr);
    numbers = font("C:\\Windows\\Fonts\\consola.ttf", 16, io.FontDefault);
    heading = font("C:\\Windows\\Fonts\\segoeuib.ttf", 16, io.FontDefault);
}
}

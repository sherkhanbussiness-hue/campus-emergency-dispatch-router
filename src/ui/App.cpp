#include "App.h"
#include "Panels.h"
#include "Theme.h"
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace ui {
namespace {
struct Session {
    GLFWwindow* window = nullptr;
    bool platform = false, renderer = false;

    ~Session() {
        if (renderer) ImGui_ImplOpenGL3_Shutdown();
        if (platform) ImGui_ImplGlfw_Shutdown();
        if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
        if (window) glfwDestroyWindow(window);
        glfwTerminate();
    }
};

float contentScale(GLFWwindow* window) {
    float x = 1, y = 1;
    glfwGetWindowContentScale(window, &x, &y);
    return std::max(x, y);
}
}

int App::run(const std::filesystem::path& dataDirectory) {
    glfwSetErrorCallback([](int code, const char* text) {
        std::fprintf(stderr, "GLFW %d: %s\n", code, text);
    });
    if (!glfwInit()) throw std::runtime_error("Cannot initialize GLFW");
    Session session;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
    session.window = glfwCreateWindow(1600, 900, "Campus Dispatch", nullptr, nullptr);
    GLFWwindow* window = session.window;
    if (!window) throw std::runtime_error("Cannot create OpenGL 3 window");
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glfwSetWindowSizeLimits(window, 900, 600, GLFW_DONT_CARE, GLFW_DONT_CARE);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = "campus-dispatch.ini";
    configureTheme(contentScale(window));
    session.platform = ImGui_ImplGlfw_InitForOpenGL(window, true);
    if (!session.platform) throw std::runtime_error("Cannot initialize ImGui GLFW input");
    session.renderer = ImGui_ImplOpenGL3_Init("#version 130");
    if (!session.renderer) throw std::runtime_error("Cannot initialize ImGui OpenGL renderer");

    sim::Simulation sim;
    Panels panels;
    panels.init(sim, dataDirectory);
    double acc = 0.0, last = glfwGetTime();
    constexpr double kStep = 0.1;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        const double now = glfwGetTime();
        const double frame = std::min(now - last, 0.25);
        last = now;

        sim.applyPending();
        if (!panels.paused) {
            acc += frame * panels.speed;
            for (int i = 0; i < 100 && acc >= kStep; ++i, acc -= kStep)
                sim.step(kStep);
        }
        const float dpi = contentScale(window);
        if (std::abs(dpi - scale) > 0.01f) {
            ImGui_ImplOpenGL3_DestroyFontsTexture();
            configureTheme(dpi);
            ImGui_ImplOpenGL3_CreateFontsTexture();
            panels.requestFit();
        }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        panels.draw(sim, frame);
        ImGui::Render();
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        const auto bg = color(kApp);
        glClearColor(bg.x, bg.y, bg.z, bg.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED)) glfwWaitEventsTimeout(0.05);
    }
    return 0;
}
}

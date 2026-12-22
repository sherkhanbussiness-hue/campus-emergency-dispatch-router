# Third-party notices

The [project MIT license](LICENSE) covers the original Campus Dispatch material. The following components retain their own copyrights and license terms. CMake fetches their sources at build time.

| Component | Use | License and notices |
| --- | --- | --- |
| [GLFW 3.4](https://github.com/glfw/glfw/tree/3.4) | Desktop windows and input | [zlib](licenses/GLFW.md) |
| [Dear ImGui 1.91.5-docking](https://github.com/ocornut/imgui/tree/v1.91.5-docking) | Desktop interface and rendering | [MIT](licenses/ImGui.txt) |
| [JSON for Modern C++ 3.11.3](https://github.com/nlohmann/json/tree/v3.11.3) | Map and incident data parsing | [MIT](licenses/nlohmann-json.txt) |
| [Catch2 3.7.1](https://github.com/catchorg/Catch2/tree/v3.7.1) | Tests only, copyright Catch2 Authors | [Boost Software License 1.0](licenses/Catch2.txt) |

The [embedded component notices](licenses/Embedded.txt) cover the ProggyClean fallback font, OpenGL definitions and loader, stb code, Japanese glyph ranges and SDL gamepad mappings. The desktop app reads Segoe UI and Consolas from Windows when available. The project does not redistribute those Windows fonts.

The portable Windows build also includes the runtime notices for MinGW-w64, GCC and winpthreads in the `licenses/crt`, `licenses/gcc-libs` and `licenses/winpthreads` directories. Other toolchains may use different runtimes.

The browser demo uses the project's own JavaScript router and campus data. GitHub and Windows names and marks belong to their respective owners.

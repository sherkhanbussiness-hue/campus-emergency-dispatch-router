cmake_minimum_required(VERSION 3.24)
project(CampusDispatch LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.5-docking)
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.7.1)
FetchContent_MakeAvailable(glfw imgui json Catch2)
find_package(OpenGL REQUIRED)

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

add_library(core STATIC src/core/Graph.cpp src/core/Pathfinding.cpp)
target_include_directories(core PUBLIC src)

add_library(sim STATIC
  src/sim/Simulation.cpp src/sim/Dispatcher.cpp
  src/sim/MapLoader.cpp src/sim/ScriptLoader.cpp)
target_link_libraries(sim PUBLIC core PRIVATE nlohmann_json::nlohmann_json)

add_executable(dispatch_gui
  apps/gui_main.cpp src/ui/App.cpp src/ui/MapCanvas.cpp src/ui/Panels.cpp src/ui/Theme.cpp)
target_link_libraries(dispatch_gui PRIVATE sim imgui)

add_executable(dispatch_cli apps/cli_main.cpp)
target_link_libraries(dispatch_cli PRIVATE sim)

# Both apps share an output directory. Refresh data and notices even without relinking.
add_custom_target(dispatch_assets
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:dispatch_gui>/data"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/data/campus.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/data/demo_events.json"
    "$<TARGET_FILE_DIR:dispatch_gui>/data"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    "$<TARGET_FILE_DIR:dispatch_gui>"
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/licenses"
    "$<TARGET_FILE_DIR:dispatch_gui>/licenses"
  VERBATIM)
add_dependencies(dispatch_gui dispatch_assets)
add_dependencies(dispatch_cli dispatch_assets)

enable_testing()
add_executable(dsa_tests
  tests/test_heap.cpp tests/test_hashmap.cpp tests/test_containers.cpp
  tests/test_graph.cpp tests/test_pathfinding.cpp tests/test_sim.cpp)
target_link_libraries(dsa_tests PRIVATE sim Catch2::Catch2WithMain)
target_compile_definitions(dsa_tests PRIVATE DATA_DIR="${CMAKE_SOURCE_DIR}/data")
add_test(NAME dsa_tests COMMAND dsa_tests)

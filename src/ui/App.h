#pragma once
#include <filesystem>

namespace ui {
class App {
public:
    int run(const std::filesystem::path& dataDirectory);
};
}

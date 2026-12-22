#include "ui/App.h"
#include <exception>
#include <iostream>

int main(int, char** argv) {
    try {
        const auto dir = std::filesystem::absolute(argv[0]).parent_path();
        return ui::App{}.run(dir / "data");
    } catch (const std::exception& error) {
        std::cerr << "dispatch_gui: " << error.what() << '\n';
        return 1;
    }
}

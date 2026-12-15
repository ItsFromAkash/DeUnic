#include "DeUnicCefApp.h"

#include <cstdlib>
#include <filesystem>

int main(int argc, char** argv) {
    CefMainArgs args(argc, argv);
    const char* xdg = std::getenv("XDG_DATA_HOME");
    const char* home = std::getenv("HOME");
    const auto data = xdg ? std::filesystem::path(xdg) / "deunic"
        : std::filesystem::path(home ? home : ".") / ".local/share/deunic";
    return RunDeUnicCef(args, data);
}

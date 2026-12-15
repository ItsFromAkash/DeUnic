#include "DeUnicCefApp.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    const char* cefTempDir = std::getenv("DEUNIC_CEF_TMPDIR");
    if (!cefTempDir || *cefTempDir == '\0')
        cefTempDir = "/tmp";
    if (setenv("TMPDIR", cefTempDir, 1) != 0) {
        std::cerr << "Failed to set CEF temporary directory to " << cefTempDir
                  << ": " << std::strerror(errno) << '\n';
        return 1;
    }

    CefMainArgs args(argc, argv);
    const char* xdg = std::getenv("XDG_DATA_HOME");
    const char* home = std::getenv("HOME");
    const auto data = xdg ? std::filesystem::path(xdg) / "deunic"
        : std::filesystem::path(home ? home : ".") / ".local/share/deunic";
    return RunDeUnicCef(args, data);
}

#include "DeUnicCefApp.h"

#include <cstdlib>
#include <filesystem>
#include <windows.h>

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, wchar_t*, int) {
    CefMainArgs args(instance);
    const wchar_t* localAppData = _wgetenv(L"LOCALAPPDATA");
    const auto data = localAppData
        ? std::filesystem::path(localAppData) / L"DeUnic"
        : std::filesystem::current_path() / L"DeUnic";
    return RunDeUnicCef(args, data);
}

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace deunic::platform {

struct PickedPath {
    std::filesystem::path path;
    std::string name;
    std::uint64_t size = 0;
    bool directory = false;
};

// Shows the native file picker (GTK on Linux, IFileDialog on Windows).
// Returns an empty list when the user cancels the dialog.
std::vector<PickedPath> pickFiles();

// Shows the native folder picker. subfolder=false picks one folder;
// the returned list has exactly one entry on success.
std::vector<PickedPath> pickFolder();

} // namespace deunic::platform

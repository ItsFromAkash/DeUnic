#include "FileDialog.h"

#include "DeUnicSharing.h"

namespace deunic::platform {
namespace {

PickedPath makePicked(const std::filesystem::path& path) {
    PickedPath picked;
    picked.path = path;
    picked.name = path.filename().string();
    if (picked.name.empty()) picked.name = path.string();
    std::error_code error;
    picked.directory = std::filesystem::is_directory(path, error);
    picked.size = transferItemSize(path);
    return picked;
}

} // namespace
} // namespace deunic::platform

#if defined(__linux__)
#include <gtk/gtk.h>

#include <cstdio>
#include <memory>

namespace deunic::platform {
namespace {

std::vector<PickedPath> pickWithZenity(bool folder) {
    std::string command = folder
        ? "zenity --file-selection --directory --title=DeUnic 2>/dev/null"
        : "zenity --file-selection --multiple --separator=$'\\x1f' --title=DeUnic 2>/dev/null";
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(command.c_str(), "r"), &pclose);
    if (!pipe) return {};
    std::string output;
    char buffer[4096];
    while (std::fgets(buffer, sizeof(buffer), pipe.get()) != nullptr)
        output += buffer;
    pipe.reset();
    std::vector<PickedPath> result;
    std::size_t start = 0;
    while (start <= output.size()) {
        const auto end = folder ? output.find('\n', start) : output.find('\x1f', start);
        const std::string line = output.substr(start, end == std::string::npos ? std::string::npos : end - start);
        const auto trimmedEnd = line.find_last_not_of("\r\n");
        const std::string path = trimmedEnd == std::string::npos ? "" : line.substr(0, trimmedEnd + 1);
        if (!path.empty() && std::filesystem::exists(path))
            result.push_back(makePicked(path));
        if (end == std::string::npos) break;
        start = end + 1;
        if (!folder && result.size() > 0 && line.empty()) break;
    }
    return result;
}

std::vector<PickedPath> pickWithGtk(bool folder) {
    if (!gtk_init_check(nullptr, nullptr))
        return pickWithZenity(folder);
    GtkWidget* dialog = gtk_file_chooser_dialog_new(
        folder ? "Select folder" : "Select files",
        nullptr,
        folder ? GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER : GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Cancel", GTK_RESPONSE_CANCEL,
        folder ? "_Select" : "_Open", GTK_RESPONSE_ACCEPT,
        nullptr);
    if (!dialog) return {};
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(dialog), !folder);
    std::vector<PickedPath> result;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        GSList* files = gtk_file_chooser_get_files(GTK_FILE_CHOOSER(dialog));
        for (GSList* item = files; item != nullptr; item = item->next) {
            auto* file = static_cast<GFile*>(item->data);
            gchar* path = g_file_get_path(file);
            if (path) {
                result.push_back(makePicked(path));
                g_free(path);
            }
        }
        g_slist_free_full(files, g_object_unref);
    }
    gtk_widget_destroy(dialog);
    return result;
}

} // namespace

std::vector<PickedPath> pickFiles() { return pickWithGtk(false); }
std::vector<PickedPath> pickFolder() { return pickWithGtk(true); }

} // namespace deunic::platform

#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <shobjidl.h>
#include <windows.h>

#include <combaseapi.h>

namespace deunic::platform {
namespace {

std::vector<PickedPath> pickWithCom(bool folder) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool ownCom = SUCCEEDED(hr);
    IFileDialog* dialog = nullptr;
    hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&dialog));
    if (FAILED(hr) || !dialog) {
        if (ownCom) CoUninitialize();
        return {};
    }
    if (folder) {
        dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHECKDIFDIRECTORY);
    } else {
        dialog->SetOptions(FOS_ALLOWMULTIFILE | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    }
    std::vector<PickedPath> result;
    if (SUCCEEDED(dialog->Show(nullptr))) {
        IShellItemArray* items = nullptr;
        if (SUCCEEDED(dialog->GetResults(&items)) && items) {
            items->GetCount(nullptr);
            DWORD count = 0;
            items->GetCount(&count);
            for (DWORD i = 0; i < count; ++i) {
                IShellItem* item = nullptr;
                if (SUCCEEDED(items->GetItemAt(i, &item)) && item) {
                    PWSTR path = nullptr;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                        int needed = WideCharToMultiByte(CP_UTF8, 0, path, -1, nullptr, 0, nullptr, nullptr);
                        if (needed > 0) {
                            std::string utf8(static_cast<std::size_t>(needed - 1), '\0');
                            WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8.data(), needed, nullptr, nullptr);
                            result.push_back(makePicked(utf8));
                        }
                        CoTaskMemFree(path);
                    }
                    item->Release();
                }
            }
            items->Release();
        }
    }
    dialog->Release();
    if (ownCom) CoUninitialize();
    return result;
}

} // namespace

std::vector<PickedPath> pickFiles() { return pickWithCom(false); }
std::vector<PickedPath> pickFolder() { return pickWithCom(true); }

} // namespace deunic::platform

#else
namespace deunic::platform {
std::vector<PickedPath> pickFiles() { return {}; }
std::vector<PickedPath> pickFolder() { return {}; }
} // namespace deunic::platform
#endif

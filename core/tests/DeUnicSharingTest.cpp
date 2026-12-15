#include "DeUnicSharing.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

} // namespace

int main() {
    try {
        expect(!deunic::TransferPathValidator::validateRelativePath("../secret"),
               "parent traversal must be rejected");
        expect(!deunic::TransferPathValidator::validateRelativePath("/tmp/secret"),
               "absolute paths must be rejected");
        expect(deunic::TransferPathValidator::validateRelativePath("folder/file.txt"),
               "nested relative paths must be accepted");

        const auto temp = std::filesystem::temp_directory_path() / "deunic-sharing-test";
        std::filesystem::remove_all(temp);
        std::filesystem::create_directories(temp / "folder");
        {
            std::ofstream file(temp / "folder" / "hello.txt", std::ios::binary);
            file << "hello";
        }
        {
            std::ofstream file(temp / "folder" / "empty.bin", std::ios::binary);
        }

        const auto manifest = deunic::buildTransferManifest({temp / "folder"});
        expect(manifest.size() == 3, "folder manifest should contain root and files");
        expect(deunic::manifestSize(manifest) == 5,
               "manifest should report the exact file byte size");
        expect(deunic::sha256File(temp / "folder" / "hello.txt") ==
                   "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824",
               "SHA-256 implementation should hash file content");

        std::filesystem::remove_all(temp);
    } catch (const std::exception& error) {
        std::cerr << "DeUnicSharingTest failed: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

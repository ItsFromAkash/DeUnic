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

        // Discovery announcements: only strictly valid real devices parse.
        const std::string fingerprint(64, 'a');
        const auto valid = deunic::parseDiscoveryAnnouncement(
            "DEUNIC1|deunic-abc123|My Laptop|Linux|47778|" + fingerprint + "|app");
        expect(valid.has_value(), "valid app announcement parses");
        expect(!valid->testPeer, "app announcement is not a test peer");
        expect(valid->transferPort == 47778, "transfer port parses");

        const auto legacy = deunic::parseDiscoveryAnnouncement(
            "DEUNIC1|deunic-abc123|My Laptop|Linux|47778|" + fingerprint);
        expect(legacy.has_value() && !legacy->testPeer,
               "legacy 6-field announcement still parses as an app");

        const auto testPeer = deunic::parseDiscoveryAnnouncement(
            "DEUNIC1|deunic-abc123|LanPeerSender|Linux-test|47778|" + fingerprint + "|test");
        expect(testPeer.has_value() && testPeer->testPeer,
               "kind=test / *-test platform is flagged as a test peer");
        const auto oldTestPeer = deunic::parseDiscoveryAnnouncement(
            "DEUNIC1|deunic-abc123|LanPeer|Linux-test|47778|" + fingerprint);
        expect(oldTestPeer.has_value() && oldTestPeer->testPeer,
               "older test binaries are caught by their -test platform");

        expect(!deunic::parseDiscoveryAnnouncement(
                    "DEUNIC1|deunic-abc123|My Laptop|Linux|0|" + fingerprint + "|app"),
               "port zero is rejected");
        expect(!deunic::parseDiscoveryAnnouncement(
                    "DEUNIC1|deunic-abc123|My Laptop|Linux|70000|" + fingerprint + "|app"),
               "out-of-range port must not wrap into a valid one");
        expect(!deunic::parseDiscoveryAnnouncement(
                    "DEUNIC1|deunic-abc123|My Laptop|Linux|abc|" + fingerprint + "|app"),
               "non-numeric port is rejected");
        expect(!deunic::parseDiscoveryAnnouncement(
                    "DEUNIC1|deunic-abc123|My Laptop|Linux|47778|tooshort|app"),
               "non-SHA-256 fingerprint is rejected");
        expect(!deunic::parseDiscoveryAnnouncement(
                    "DEUNIC1||My Laptop|Linux|47778|" + fingerprint + "|app"),
               "empty device id is rejected");
        expect(!deunic::parseDiscoveryAnnouncement("HELLO garbage"),
               "foreign datagrams are rejected");

        std::filesystem::remove_all(temp);
    } catch (const std::exception& error) {
        std::cerr << "DeUnicSharingTest failed: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

#include "DeUnicTransfer.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <thread>

namespace {

void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template <typename Predicate>
void waitFor(Predicate&& predicate, int timeoutMs, const char* what) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    throw std::runtime_error(std::string("timeout waiting for: ") + what);
}

deunic::TransferProgress findTransfer(const std::vector<deunic::TransferProgress>& list,
                                      const std::string& id) {
    for (const auto& progress : list)
        if (progress.transferId == id) return progress;
    throw std::runtime_error("transfer not found: " + id);
}

void writePatternFile(const std::filesystem::path& path, std::uint64_t size,
                      unsigned int seed) {
    std::ofstream output(path, std::ios::binary);
    std::array<char, 64 * 1024> buffer{};
    std::uint64_t remaining = size;
    std::uint64_t chunkIndex = 0;
    while (remaining > 0) {
        const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        for (std::size_t i = 0; i < chunk; ++i)
            buffer[i] = static_cast<char>((seed + chunkIndex * 131 + i * 17) & 0xff);
        output.write(buffer.data(), static_cast<std::streamsize>(chunk));
        remaining -= chunk;
        ++chunkIndex;
    }
}

} // namespace

int main() {
    try {
        namespace fs = std::filesystem;
        const auto base = fs::temp_directory_path() /
            ("deunic-transfer-test-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::remove_all(base);
        fs::create_directories(base);

        const std::uint16_t portA = 47881;
        const std::uint16_t portB = 47882;

        deunic::TransferManager::Config configA;
        configA.dataDir = base / "a-data";
        configA.deviceName = "Tester A";
        configA.platform = "Linux";
        configA.receiveDir = base / "a-recv";
        configA.listenPort = portA;

        deunic::TransferManager::Config configB;
        configB.dataDir = base / "b-data";
        configB.deviceName = "Tester B";
        configB.platform = "Linux";
        configB.receiveDir = base / "b-recv";
        configB.listenPort = portB;

        deunic::TransferManager managerA(configA);
        deunic::TransferManager managerB(configB);

        std::mutex eventsMutex;
        std::vector<deunic::TransferEvent> eventsA;
        std::vector<deunic::TransferEvent> eventsB;
        expect(managerA.start([&](const deunic::TransferEvent& e) {
            std::lock_guard<std::mutex> lock(eventsMutex);
            eventsA.push_back(e);
        }), "manager A should start");
        expect(managerB.start([&](const deunic::TransferEvent& e) {
            std::lock_guard<std::mutex> lock(eventsMutex);
            eventsB.push_back(e);
        }), "manager B should start");

        const std::string idA = managerA.identity().deviceId;
        const std::string idB = managerB.identity().deviceId;
        expect(!idA.empty() && !idB.empty() && idA != idB, "device ids must be distinct");
        expect(managerA.identity().fingerprint.size() == 64, "fingerprint must be SHA-256 hex");

        managerA.setDeviceResolver([&](const std::string& deviceId) -> std::optional<deunic::SharingDevice> {
            if (deviceId != idB) return std::nullopt;
            deunic::SharingDevice device;
            device.id = idB;
            device.name = "Tester B";
            device.platform = "Linux";
            device.address = "127.0.0.1";
            device.transferPort = portB;
            device.fingerprint = managerB.identity().fingerprint;
            return device;
        });
        managerB.setDeviceResolver([&](const std::string& deviceId) -> std::optional<deunic::SharingDevice> {
            if (deviceId != idA) return std::nullopt;
            deunic::SharingDevice device;
            device.id = idA;
            device.name = "Tester A";
            device.platform = "Linux";
            device.address = "127.0.0.1";
            device.transferPort = portA;
            device.fingerprint = managerA.identity().fingerprint;
            return device;
        });

        const auto srcRoot = base / "src";
        fs::create_directories(srcRoot / "folder" / "empty-dir");
        fs::create_directories(srcRoot / "folder" / "sub");
        {
            std::ofstream hello(srcRoot / "folder" / "hello.txt", std::ios::binary);
            hello << "hello deunic";
        }
        { std::ofstream empty(srcRoot / "folder" / "empty.bin", std::ios::binary); }
        writePatternFile(srcRoot / "folder" / "sub" / "nested.bin", 1u << 20, 7);
        {
            std::ofstream single(srcRoot / "single.txt", std::ios::binary);
            single << "single file payload";
        }

        // 1) An unpaired device may offer a transfer; the receiver's Reject
        //    cancels it and does not trust the device.
        {
            const std::string txId = managerA.sendTo(idB, {srcRoot / "single.txt"});
            expect(!txId.empty(), "send should create a session");
            std::string incomingId;
            waitFor([&] {
                const auto pending = managerB.pendingIncoming();
                if (!pending.empty()) {
                    incomingId = pending.front().incomingId;
                    return true;
                }
                return false;
            }, 15000, "unpaired offer reaches receiver prompt");
            managerB.respondIncoming(incomingId, false);
            waitFor([&] {
                const auto p = findTransfer(managerA.transfers(), txId);
                return p.status == deunic::TransferStatus::Cancelled;
            }, 15000, "rejected unpaired send becomes cancelled");
            expect(!managerB.isPaired(idA), "rejected peer must not become trusted");
            expect(!managerA.isPaired(idB), "sender must not trust a rejecting peer");
        }

        // 1b) Accepting an offer from an unpaired device completes the
        //     transfer and trusts that device on both sides.
        {
            const std::string txId = managerA.sendTo(idB, {srcRoot / "single.txt"});
            expect(!txId.empty(), "unpaired send should create a session");
            std::string incomingId;
            waitFor([&] {
                const auto pending = managerB.pendingIncoming();
                if (!pending.empty()) {
                    incomingId = pending.front().incomingId;
                    return true;
                }
                return false;
            }, 15000, "unpaired offer for accept test");
            managerB.respondIncoming(incomingId, true);
            waitFor([&] {
                const auto p = findTransfer(managerA.transfers(), txId);
                return p.status == deunic::TransferStatus::Completed;
            }, 30000, "unpaired accepted transfer completes");
            expect(managerB.isPaired(idA), "receiver must trust an accepted peer");
            expect(managerA.isPaired(idB), "sender must trust an accepting peer");
            expect(deunic::sha256File(base / "b-recv" / "single.txt") ==
                       deunic::sha256File(srcRoot / "single.txt"),
                   "unpaired accepted file hash must match source");
        }

        // 2) Pairing with matching codes.
        expect(managerA.requestPairing(idB), "pairing request should start");
        std::string pairingId;
        std::string incomingCode;
        waitFor([&] {
            const auto pending = managerB.pendingPairingRequests();
            if (!pending.empty()) {
                pairingId = pending.front().incomingId;
                incomingCode = pending.front().code;
                return true;
            }
            return false;
        }, 15000, "incoming pairing request");
        expect(incomingCode.size() == 6, "pairing code must be 6 digits");

        std::string outgoingCode;
        waitFor([&] {
            std::lock_guard<std::mutex> lock(eventsMutex);
            for (const auto& event : eventsA) {
                if (event.kind == deunic::TransferEventKind::PairingRequest &&
                    event.pairing.outgoing && !event.pairing.code.empty()) {
                    outgoingCode = event.pairing.code;
                    return true;
                }
            }
            return false;
        }, 5000, "outgoing pairing code event");
        expect(outgoingCode == incomingCode, "pairing codes must match on both sides");

        managerB.respondPairing(pairingId, true);
        waitFor([&] { return managerA.isPaired(idB); }, 15000, "A trusts B");
        waitFor([&] { return managerB.isPaired(idA); }, 15000, "B trusts A");

        // 3) Folder + single file transfer.
        {
            const std::string txId = managerA.sendTo(
                idB, {srcRoot / "folder", srcRoot / "single.txt"});
            expect(!txId.empty(), "send should create a session");
            std::string incomingId;
            waitFor([&] {
                const auto pending = managerB.pendingIncoming();
                if (!pending.empty()) {
                    incomingId = pending.front().incomingId;
                    expect(pending.front().totalBytes > 0, "offer must report total bytes");
                    bool sawHello = false, sawEmptyDir = false;
                    for (const auto& item : pending.front().items) {
                        if (item.relativePath == "folder/hello.txt") sawHello = true;
                        if (item.relativePath == "folder/empty-dir" && item.directory) sawEmptyDir = true;
                    }
                    expect(sawHello, "offer must contain folder/hello.txt");
                    expect(sawEmptyDir, "offer must contain empty directory");
                    return true;
                }
                return false;
            }, 15000, "incoming transfer offer");
            managerB.respondIncoming(incomingId, true);
            waitFor([&] {
                const auto p = findTransfer(managerA.transfers(), txId);
                return p.status == deunic::TransferStatus::Completed;
            }, 30000, "folder transfer completion");

            expect(fs::exists(base / "b-recv" / "folder" / "hello.txt"), "hello.txt received");
            expect(fs::is_directory(base / "b-recv" / "folder" / "empty-dir"), "empty dir received");
            expect(fs::exists(base / "b-recv" / "single.txt"), "single.txt received");
            expect(deunic::sha256File(base / "b-recv" / "folder" / "sub" / "nested.bin") ==
                       deunic::sha256File(srcRoot / "folder" / "sub" / "nested.bin"),
                   "nested file hash must match");
            expect(deunic::sha256File(base / "b-recv" / "folder" / "hello.txt") ==
                       deunic::sha256File(srcRoot / "folder" / "hello.txt"),
                   "hello.txt hash must match");
        }

        // 4) The same protocol must work in the opposite direction.
        {
            const std::string txId = managerB.sendTo(idA, {srcRoot / "single.txt"});
            expect(!txId.empty(), "reverse-direction send should create a session");
            std::string incomingId;
            waitFor([&] {
                const auto pending = managerA.pendingIncoming();
                if (pending.empty()) return false;
                incomingId = pending.front().incomingId;
                expect(pending.front().senderId == idB,
                       "reverse offer must identify the Android-side peer");
                return true;
            }, 15000, "reverse-direction incoming offer");
            managerA.respondIncoming(incomingId, true);
            waitFor([&] {
                return findTransfer(managerB.transfers(), txId).status ==
                       deunic::TransferStatus::Completed;
            }, 30000, "reverse-direction transfer completion");
            expect(deunic::sha256File(base / "a-recv" / "single.txt") ==
                       deunic::sha256File(srcRoot / "single.txt"),
                   "reverse-direction file hash must match source");
        }

        // 5) Concurrent same-name transfers must not collide at the receiver.
        {
            const std::string firstId = managerA.sendTo(idB, {srcRoot / "single.txt"});
            const std::string secondId = managerA.sendTo(idB, {srcRoot / "single.txt"});
            expect(!firstId.empty() && !secondId.empty(), "concurrent sends should start");
            std::vector<std::string> incomingIds;
            waitFor([&] {
                for (const auto& offer : managerB.pendingIncoming()) {
                    if (std::find(incomingIds.begin(), incomingIds.end(), offer.incomingId) ==
                        incomingIds.end()) {
                        incomingIds.push_back(offer.incomingId);
                    }
                }
                return incomingIds.size() == 2;
            }, 15000, "both concurrent offers");
            for (const auto& incomingId : incomingIds)
                managerB.respondIncoming(incomingId, true);
            waitFor([&] {
                const auto first = findTransfer(managerA.transfers(), firstId).status;
                const auto second = findTransfer(managerA.transfers(), secondId).status;
                return first == deunic::TransferStatus::Completed &&
                       second == deunic::TransferStatus::Completed;
            }, 30000, "concurrent transfer completion");
            expect(deunic::sha256File(base / "b-recv" / "single.txt (3)") ==
                       deunic::sha256File(srcRoot / "single.txt"),
                   "first concurrent destination must preserve its contents");
            expect(deunic::sha256File(base / "b-recv" / "single.txt (4)") ==
                       deunic::sha256File(srcRoot / "single.txt"),
                   "second concurrent destination must preserve its contents");
        }

        // 6) Receiver reject.
        {
            const std::string txId = managerA.sendTo(idB, {srcRoot / "single.txt"});
            std::string incomingId;
            waitFor([&] {
                const auto pending = managerB.pendingIncoming();
                if (!pending.empty()) {
                    incomingId = pending.front().incomingId;
                    return true;
                }
                return false;
            }, 15000, "incoming offer for reject test");
            managerB.respondIncoming(incomingId, false);
            waitFor([&] {
                const auto p = findTransfer(managerA.transfers(), txId);
                return p.status == deunic::TransferStatus::Cancelled;
            }, 15000, "rejected transfer becomes cancelled");
        }

        // 7) Cancel mid-transfer then resume via retry.
        const auto bigPath = srcRoot / "big.bin";
        writePatternFile(bigPath, 96ull * 1024 * 1024, 42);
        {
            const std::string txId = managerA.sendTo(idB, {bigPath});
            std::string incomingId;
            waitFor([&] {
                const auto pending = managerB.pendingIncoming();
                if (!pending.empty()) {
                    incomingId = pending.front().incomingId;
                    return true;
                }
                return false;
            }, 15000, "incoming offer for big file");
            managerB.respondIncoming(incomingId, true);
            const auto bigSize = fs::file_size(bigPath);
            waitFor([&] {
                for (const auto& p : managerB.transfers())
                    if (!p.outgoing && p.totalBytes == bigSize &&
                        p.transferredBytes > 1024 * 1024) return true;
                return false;
            }, 60000, "receiver progress beyond 1 MiB");
            expect(managerA.cancelTransfer(txId), "cancel should succeed");
            waitFor([&] {
                const auto p = findTransfer(managerA.transfers(), txId);
                return p.status == deunic::TransferStatus::Cancelled;
            }, 15000, "cancelled status");

            const auto partPath = base / "b-recv" / "big.bin.part";
            waitFor([&] { return fs::exists(partPath) && fs::file_size(partPath) > 0; },
                    10000, "partial file kept for resume");
            const auto partSize = fs::file_size(partPath);
            expect(partSize < fs::file_size(bigPath), "partial file must be incomplete");

            expect(managerA.retryTransfer(txId), "retry should succeed");
            waitFor([&] {
                const auto pending = managerB.pendingIncoming();
                if (!pending.empty()) {
                    managerB.respondIncoming(pending.front().incomingId, true);
                    return true;
                }
                return false;
            }, 15000, "incoming offer for resumed transfer");
            waitFor([&] {
                const auto p = findTransfer(managerA.transfers(), txId);
                return p.status == deunic::TransferStatus::Completed;
            }, 60000, "resumed transfer completion");
            expect(deunic::sha256File(base / "b-recv" / "big.bin") ==
                       deunic::sha256File(bigPath),
                   "resumed file hash must match source");
            expect(!fs::exists(partPath), "partial file must be finalized after resume");
        }

        // 8) Download location: validation, persistence across restart, transfer into it.
        {
            std::string error;
            const auto customDir = base / "custom-downloads" / "nested";
            expect(managerB.setReceiveDir(customDir, error), "valid custom folder accepted");
            expect(fs::is_directory(customDir), "custom folder created");
            expect(managerB.receiveDir() == fs::weakly_canonical(customDir),
                   "receive dir applied");

            expect(!managerB.setReceiveDir(srcRoot / "single.txt", error),
                   "file path must be rejected");
            expect(!error.empty(), "rejected file path explains itself");
            expect(managerB.receiveDir() == fs::weakly_canonical(customDir),
                   "receive dir unchanged after file path rejection");

            expect(!managerB.setReceiveDir(fs::path{}, error), "empty path must be rejected");
            expect(managerB.receiveDir() == fs::weakly_canonical(customDir),
                   "receive dir unchanged after empty path rejection");

#ifndef _WIN32
            // Some filesystems ignore POSIX permissions; only require rejection
            // when writes are actually denied in this environment.
            const auto readOnlyDir = base / "read-only-downloads";
            fs::create_directories(readOnlyDir);
            fs::permissions(readOnlyDir,
                            fs::perms::owner_read | fs::perms::owner_exec,
                            fs::perm_options::replace);
            bool writesDenied = false;
            {
                std::ofstream writeCheck(readOnlyDir / ".write-check", std::ios::binary);
                writesDenied = !writeCheck;
            }
            fs::remove(readOnlyDir / ".write-check");
            if (writesDenied) {
                error.clear();
                expect(!managerB.setReceiveDir(readOnlyDir, error),
                       "unwritable folder must be rejected");
                expect(managerB.receiveDir() == fs::weakly_canonical(customDir),
                       "receive dir unchanged after unwritable rejection");
            }
            fs::permissions(readOnlyDir, fs::perms::owner_all, fs::perm_options::replace);
#endif

            const std::string txId = managerA.sendTo(idB, {srcRoot / "single.txt"});
            expect(!txId.empty(), "send to custom folder should create a session");
            std::string incomingId;
            waitFor([&] {
                const auto pending = managerB.pendingIncoming();
                if (!pending.empty()) {
                    incomingId = pending.front().incomingId;
                    return true;
                }
                return false;
            }, 15000, "incoming offer for custom folder transfer");
            managerB.respondIncoming(incomingId, true);
            waitFor([&] {
                const auto p = findTransfer(managerA.transfers(), txId);
                return p.status == deunic::TransferStatus::Completed;
            }, 30000, "custom folder transfer completion");
            expect(fs::exists(customDir / "single.txt"), "file received into custom folder");
            expect(deunic::sha256File(customDir / "single.txt") ==
                       deunic::sha256File(srcRoot / "single.txt"),
                   "custom folder file hash must match source");

            managerB.stop();
            deunic::TransferManager managerB2(configB);
            expect(managerB2.start([](const deunic::TransferEvent&) {}),
                   "restarted manager should start");
            expect(managerB2.receiveDir() == fs::weakly_canonical(customDir),
                   "download location remembered across restart");
            managerB2.stop();
        }

        // 9) Finished-history lifecycle: completed transfers cannot be
        //    retried (that would silently re-send), but can be dismissed;
        //    clearing removes all remaining finished entries.
        {
            std::string completedId;
            for (const auto& p : managerA.transfers())
                if (p.outgoing && p.status == deunic::TransferStatus::Completed) {
                    completedId = p.transferId;
                    break;
                }
            expect(!completedId.empty(), "a completed outgoing transfer exists");
            expect(!managerA.retryTransfer(completedId),
                   "completed transfer must not be retryable");
            expect(managerA.dismissTransfer(completedId),
                   "completed transfer can be dismissed");
            expect(!managerA.dismissTransfer(completedId),
                   "dismissing again finds nothing");
            expect(!managerA.dismissTransfer("tx-does-not-exist"),
                   "unknown transfer cannot be dismissed");
            bool stillListed = false;
            for (const auto& p : managerA.transfers())
                if (p.transferId == completedId) stillListed = true;
            expect(!stillListed, "dismissed transfer leaves the history");

            const std::size_t removed = managerA.clearFinishedTransfers();
            expect(removed > 0, "clearing removes finished transfers");
            for (const auto& p : managerA.transfers()) {
                expect(p.status != deunic::TransferStatus::Completed &&
                           p.status != deunic::TransferStatus::Failed &&
                           p.status != deunic::TransferStatus::Cancelled,
                       "no finished transfers remain after clear");
            }
        }

        managerA.stop();
        managerB.stop();
        fs::remove_all(base);
        std::cout << "DeUnicTransferTest passed\n";
    } catch (const std::exception& error) {
        std::cerr << "DeUnicTransferTest failed: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

#include "DeUnicTransfer.h"

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

namespace {

std::string argValue(int argc, char** argv, const std::string& name) {
    for (int i = 1; i + 1 < argc; ++i)
        if (name == argv[i]) return argv[i + 1];
    return {};
}

bool hasFlag(int argc, char** argv, const std::string& name) {
    for (int i = 1; i < argc; ++i)
        if (name == argv[i]) return true;
    return false;
}

template <typename Predicate>
bool waitFor(Predicate&& predicate, int timeoutMs) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return predicate();
}

} // namespace

int main(int argc, char** argv) {
    const std::string dir = argValue(argc, argv, "--dir");
    const std::uint16_t port = static_cast<std::uint16_t>(
        std::stoul(argValue(argc, argv, "--port").empty() ? "47778" : argValue(argc, argv, "--port")));
    const std::string name = argValue(argc, argv, "--name").empty()
        ? "LanPeer" : argValue(argc, argv, "--name");
    const bool sendMode = hasFlag(argc, argv, "--send");
    if (dir.empty()) {
        std::cerr << "usage: deunic_lan_peer --dir D --port P [--send --peer-address IP --peer-port P --file PATH...]\n";
        return 2;
    }

    deunic::TransferManager::Config config;
    config.dataDir = std::filesystem::path(dir) / "data";
    config.deviceName = name;
    config.platform = "Linux-test";
    config.receiveDir = std::filesystem::path(dir) / "received";
    config.listenPort = port;

    deunic::TransferManager manager(config);
    if (!manager.start([](const deunic::TransferEvent& event) {
            std::cout << "EVENT " << deunic::transferEventJson(event) << std::endl;
        })) {
        std::cerr << "failed to start transfer manager on port " << port << '\n';
        return 1;
    }
    std::cout << "READY " << manager.identity().deviceId << ' '
              << manager.identity().fingerprint << std::endl;

    if (!sendMode) {
        const bool done = waitFor([&] {
            for (const auto& pairing : manager.pendingPairingRequests())
                manager.respondPairing(pairing.incomingId, true);
            for (const auto& offer : manager.pendingIncoming())
                manager.respondIncoming(offer.incomingId, true);
            for (const auto& progress : manager.transfers())
                if (!progress.outgoing && progress.status == deunic::TransferStatus::Completed)
                    return true;
            return false;
        }, 1800000);
        manager.stop();
        if (!done) {
            std::cerr << "receiver timed out\n";
            return 1;
        }
        std::cout << "PEER_DONE\n";
        return 0;
    }

    const std::string peerAddress = argValue(argc, argv, "--peer-address");
    const std::uint16_t peerPort = static_cast<std::uint16_t>(std::stoul(
        argValue(argc, argv, "--peer-port").empty() ? "47778" : argValue(argc, argv, "--peer-port")));
    deunic::SharingDevice peer;
    if (!manager.probeManualPeer(peerAddress, peerPort, peer)) {
        std::cerr << "probe failed\n";
        manager.stop();
        return 1;
    }
    manager.addManualPeer(peer);
    std::cout << "PROBED " << peer.id << ' ' << peer.name << std::endl;
    if (!manager.requestPairing(peer.id)) {
        std::cerr << "pairing request failed to start\n";
        manager.stop();
        return 1;
    }
    if (!waitFor([&] { return manager.isPaired(peer.id); }, 180000)) {
        std::cerr << "pairing timed out\n";
        manager.stop();
        return 1;
    }
    std::cout << "PAIRED " << peer.id << std::endl;

    std::vector<std::filesystem::path> files;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--file" && i + 1 < argc)
            files.emplace_back(argv[++i]);
    }
    const std::string transferId = manager.sendTo(peer.id, files);
    if (transferId.empty()) {
        std::cerr << "sendTo failed\n";
        manager.stop();
        return 1;
    }
    const bool done = waitFor([&] {
        for (const auto& progress : manager.transfers()) {
            if (progress.transferId == transferId) {
                if (progress.status == deunic::TransferStatus::Completed) return true;
                if (progress.status == deunic::TransferStatus::Failed ||
                    progress.status == deunic::TransferStatus::Cancelled) {
                    std::cerr << "transfer ended: " << progress.error << '\n';
                    return true;
                }
            }
        }
        return false;
    }, 180000);
    bool completed = false;
    for (const auto& progress : manager.transfers())
        if (progress.transferId == transferId &&
            progress.status == deunic::TransferStatus::Completed)
            completed = true;
    manager.stop();
    if (!done || !completed) return 1;
    std::cout << "PEER_DONE\n";
    return 0;
}

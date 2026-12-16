#include "DeUnicSharing.h"
#include "DeUnicTransfer.h"

#include <atomic>
#include <chrono>
#include <csignal>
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

std::atomic<bool> gStopRequested{false};

extern "C" void handleStopSignal(int) { gStopRequested.store(true); }

template <typename Predicate>
bool waitFor(Predicate&& predicate, int timeoutMs) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (gStopRequested.load() || predicate()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return predicate();
}

} // namespace

int main(int argc, char** argv) {
#if !defined(_WIN32)
    std::signal(SIGINT, handleStopSignal);
    std::signal(SIGTERM, handleStopSignal);
#endif
    const std::string dir = argValue(argc, argv, "--dir");
    const std::uint16_t port = static_cast<std::uint16_t>(
        std::stoul(argValue(argc, argv, "--port").empty() ? "47778" : argValue(argc, argv, "--port")));
    const std::string name = argValue(argc, argv, "--name").empty()
        ? "LanPeer" : argValue(argc, argv, "--name");
    const bool sendMode = hasFlag(argc, argv, "--send");
    const std::string peerNameFilter = argValue(argc, argv, "--peer-name");
    if (dir.empty()) {
        std::cerr << "usage: deunic_lan_peer --dir D --port P [--send --peer-name NAME --file PATH...]\n";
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

    // Fully automatic discovery, exactly like the real hosts: announce on
    // the LAN and resolve peers from live announcements only. This harness
    // announces itself as a TEST peer (and accepts other test peers) so a
    // leftover receiver can never show up as a real device in the desktop
    // or mobile apps; real apps still appear here normally.
    deunic::LanDiscovery discovery;
    discovery.setAcceptTestPeers(true);
    discovery.setAnnounceAsTestPeer(true);
    discovery.setOnDevicesChanged([&discovery] {
        const auto devices = discovery.devices();
        std::cout << "DISCOVERY_CHANGED count=" << devices.size() << std::endl;
        for (const auto& device : devices)
            std::cout << "  NEARBY " << device.id << ' ' << device.name << ' '
                      << device.platform << std::endl;
    });
    manager.setDeviceResolver(
        [&discovery](const std::string& id) { return discovery.findDevice(id); });
    discovery.start(manager.identity().deviceId, name, config.platform, port,
                    manager.identity().fingerprint);

    if (!sendMode) {
        // Idle-exit instead of lingering for 30 minutes announcing to the
        // LAN: a forgotten receiver must not keep "existing" as a device.
        // Override with --timeout-ms for long manual tests.
        const int receiverTimeoutMs = static_cast<int>(std::stoul(
            argValue(argc, argv, "--timeout-ms").empty()
                ? "120000" : argValue(argc, argv, "--timeout-ms")));
        const bool done = waitFor([&] {
            for (const auto& pairing : manager.pendingPairingRequests())
                manager.respondPairing(pairing.incomingId, true);
            for (const auto& offer : manager.pendingIncoming())
                manager.respondIncoming(offer.incomingId, true);
            for (const auto& progress : manager.transfers())
                if (!progress.outgoing && progress.status == deunic::TransferStatus::Completed)
                    return true;
            return false;
        }, receiverTimeoutMs);
        bool completed = false;
        if (!gStopRequested.load()) {
            for (const auto& progress : manager.transfers())
                if (!progress.outgoing && progress.status == deunic::TransferStatus::Completed)
                    completed = true;
        }
        manager.stop();
        discovery.stop();
        if (gStopRequested.load()) {
            std::cout << "PEER_STOPPED\n";
            return 130;
        }
        if (!done || !completed) {
            std::cerr << "receiver timed out\n";
            return 1;
        }
        std::cout << "PEER_DONE\n";
        return 0;
    }

    deunic::SharingDevice peer;
    const bool found = waitFor([&] {
        for (const auto& device : discovery.devices()) {
            if (peerNameFilter.empty() || device.name == peerNameFilter) {
                peer = device;
                return true;
            }
        }
        return false;
    }, 120000);
    if (!found) {
        std::cerr << "no nearby DeUnic device discovered\n";
        manager.stop();
        return 1;
    }
    std::cout << "DISCOVERED " << peer.id << ' ' << peer.name << std::endl;
    // No pairing step: sending to a discovered-but-unpaired device must work
    // (the receiver's Accept is the trust decision).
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
    discovery.stop();
    if (gStopRequested.load()) return 130;
    if (!done || !completed) return 1;
    std::cout << "PEER_DONE\n";
    return 0;
}

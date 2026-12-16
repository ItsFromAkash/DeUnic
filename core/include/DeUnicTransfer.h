#pragma once

#include "DeUnicSharing.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <semaphore>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace deunic {

struct TrustedDevice {
    std::string id;
    std::string fingerprint;
    std::string name;
};

struct DeviceIdentity {
    std::filesystem::path directory;
    std::filesystem::path keyPath;
    std::filesystem::path certPath;
    std::string deviceId;
    std::string fingerprint;

    static DeviceIdentity loadOrCreate(const std::filesystem::path& directory);
};

class PairingStore {
public:
    explicit PairingStore(std::filesystem::path path);

    bool isTrustedFingerprint(std::string_view fingerprint) const;
    bool isTrustedDevice(std::string_view deviceId, std::string_view fingerprint) const;
    bool isPaired(std::string_view deviceId) const;
    void trust(const std::string& deviceId, const std::string& fingerprint, const std::string& name);
    void untrust(std::string_view deviceId);
    std::vector<TrustedDevice> list() const;
    std::optional<TrustedDevice> find(std::string_view deviceId) const;

private:
    void loadLocked() const;
    void saveLocked() const;

    std::filesystem::path path_;
    mutable std::mutex mutex_;
    mutable std::vector<TrustedDevice> devices_;
    mutable bool loaded_ = false;
};

struct IncomingOfferInfo {
    std::string incomingId;
    std::string transferId;
    std::string senderId;
    std::string senderName;
    std::string fingerprint;
    std::vector<TransferItem> items;
    std::uint64_t totalBytes = 0;
};

struct PairingRequestInfo {
    std::string incomingId;
    std::string peerId;
    std::string peerName;
    std::string fingerprint;
    std::string code;
    bool outgoing = false;
};

enum class TransferEventKind {
    Progress,
    IncomingOffer,
    IncomingResolved,
    PairingRequest,
    PairingResolved,
    Paired,
    Unpaired,
    DevicesChanged
};

struct TransferEvent {
    TransferEventKind kind = TransferEventKind::Progress;
    TransferProgress progress;
    IncomingOfferInfo offer;
    PairingRequestInfo pairing;
    std::string peerId;
    std::string peerName;
    std::string fingerprint;
};

std::string transferEventJson(const TransferEvent& event);
std::string transferProgressJson(const TransferProgress& progress);
std::string incomingOfferJson(const IncomingOfferInfo& offer);

class TransferManager {
public:
    using EventCallback = std::function<void(const TransferEvent&)>;
    using DeviceResolver = std::function<std::optional<SharingDevice>(const std::string& deviceId)>;

    struct Config {
        std::filesystem::path dataDir;
        std::string deviceName;
        std::string platform;
        std::filesystem::path receiveDir;
        std::uint16_t listenPort = 47778;
        int maxConcurrent = 4;
    };

    explicit TransferManager(Config config);
    ~TransferManager();

    TransferManager(const TransferManager&) = delete;
    TransferManager& operator=(const TransferManager&) = delete;

    bool start(EventCallback callback);
    void stop();

    void setDeviceResolver(DeviceResolver resolver);

    const DeviceIdentity& identity() const { return identity_; }
    const Config& config() const { return config_; }
    std::filesystem::path receiveDir() const;
    bool setReceiveDir(const std::filesystem::path& dir, std::string& error);
    PairingStore& pairingStore() { return pairing_; }
    bool isPaired(const std::string& deviceId) const { return pairing_.isPaired(deviceId); }

    bool requestPairing(const std::string& peerId);
    void respondPairing(const std::string& incomingId, bool accept);
    bool unpair(const std::string& deviceId);
    std::vector<PairingRequestInfo> pendingPairingRequests() const;

    std::string sendTo(const std::string& peerId,
                       const std::vector<std::filesystem::path>& sources);
    bool cancelTransfer(const std::string& transferId);
    bool retryTransfer(const std::string& transferId);
    // Removes one finished (completed/failed/cancelled) transfer from the
    // in-memory history. Active transfers cannot be dismissed; cancel them
    // first. Returns false for unknown or still-active ids.
    bool dismissTransfer(const std::string& transferId);
    // Removes every finished transfer; returns how many were removed.
    std::size_t clearFinishedTransfers();
    std::vector<TransferProgress> transfers() const;

    std::vector<IncomingOfferInfo> pendingIncoming() const;
    void respondIncoming(const std::string& incomingId, bool accept);

private:
    struct Session;
    struct PendingDecision {
        std::mutex mutex;
        std::condition_variable condition;
        bool decided = false;
        bool accepted = false;
    };

    void serverLoop();
    void handleConnection(std::intptr_t socket);
    bool spawnWorker(std::function<void()> worker);
    void emit(const TransferEvent& event);
    void emitProgress(const std::shared_ptr<Session>& session);
    std::string newId(const char* prefix);
    std::optional<SharingDevice> resolvePeer(const std::string& peerId);
    // Drops the oldest finished sessions beyond the history cap so a long
    // running app cannot accumulate transfers (and poll payloads) forever.
    // Caller must hold sessionsMutex_.
    void pruneFinishedSessionsLocked(std::size_t keepFinished = 50);
    void runOutgoingSession(std::shared_ptr<Session> session);
    static bool waitDecision(const std::shared_ptr<PendingDecision>& decision,
                             int timeoutMs, const std::atomic<bool>* running);
    bool runPairingClient(const SharingDevice& peer, const std::string& code,
                          std::string& peerNameOut);

    Config config_;
    DeviceIdentity identity_;
    PairingStore pairing_;
    std::atomic<bool> running_{false};
    EventCallback callback_;
    mutable std::mutex callbackMutex_;
    DeviceResolver resolver_;
    mutable std::mutex resolverMutex_;
    mutable std::mutex receiveDirMutex_;
    mutable std::mutex receivePathsMutex_;
    std::condition_variable receivePathsCondition_;
    std::unordered_map<std::string, std::string> reservedReceiveRoots_;

    std::intptr_t listenSocket_ = -1;
    std::thread serverThread_;
    struct WorkerThread {
        std::thread thread;
        std::shared_ptr<std::atomic<bool>> completed;
    };
    std::mutex workersMutex_;
    std::vector<WorkerThread> workers_;
    std::counting_semaphore<> connectionSlots_{16};
    std::counting_semaphore<> slots_;

    mutable std::mutex sessionsMutex_;
    std::unordered_map<std::string, std::shared_ptr<Session>> sessions_;

    mutable std::mutex incomingMutex_;
    std::unordered_map<std::string, IncomingOfferInfo> incomingOffers_;
    std::unordered_map<std::string, std::shared_ptr<PendingDecision>> incomingDecisions_;

    mutable std::mutex pairingMutex_;
    std::unordered_map<std::string, PairingRequestInfo> pairingRequests_;
    std::unordered_map<std::string, std::shared_ptr<PendingDecision>> pairingDecisions_;
    std::unordered_map<std::string, std::shared_ptr<PendingDecision>> pairingOutDecisions_;
};

} // namespace deunic

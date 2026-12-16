#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace deunic {

class Sha256 {
public:
    Sha256() { reset(); }

    void reset() {
        state_ = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                  0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
        bufferSize_ = 0;
        totalSize_ = 0;
    }

    void update(const unsigned char* data, std::size_t length) {
        for (std::size_t i = 0; i < length; ++i) {
            buffer_[bufferSize_++] = data[i];
            if (bufferSize_ == 64) {
                transform();
                totalSize_ += 512;
                bufferSize_ = 0;
            }
        }
    }

    void update(const void* data, std::size_t length) {
        update(static_cast<const unsigned char*>(data), length);
    }

    std::string finish() {
        std::uint64_t bitLength = totalSize_ + bufferSize_ * 8;
        buffer_[bufferSize_++] = 0x80;
        if (bufferSize_ > 56) {
            while (bufferSize_ < 64) buffer_[bufferSize_++] = 0;
            transform();
            bufferSize_ = 0;
        }
        while (bufferSize_ < 56) buffer_[bufferSize_++] = 0;
        for (int i = 7; i >= 0; --i)
            buffer_[bufferSize_++] = static_cast<unsigned char>((bitLength >> (i * 8)) & 0xff);
        transform();

        static constexpr char hex[] = "0123456789abcdef";
        std::string out;
        out.reserve(64);
        for (std::uint32_t value : state_) {
            for (int shift = 28; shift >= 0; shift -= 4)
                out += hex[(value >> shift) & 0x0f];
        }
        return out;
    }

private:
    static std::uint32_t rotateRight(std::uint32_t value, std::uint32_t count) {
        return (value >> count) | (value << (32 - count));
    }

    void transform() {
        static constexpr std::uint32_t k[64] = {
            0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
            0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
            0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
            0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
            0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
            0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
            0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
            0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
        };
        std::uint32_t words[64]{};
        for (int i = 0; i < 16; ++i) {
            words[i] = (static_cast<std::uint32_t>(buffer_[i * 4]) << 24)
                     | (static_cast<std::uint32_t>(buffer_[i * 4 + 1]) << 16)
                     | (static_cast<std::uint32_t>(buffer_[i * 4 + 2]) << 8)
                     | static_cast<std::uint32_t>(buffer_[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            std::uint32_t s0 = rotateRight(words[i-15],7) ^ rotateRight(words[i-15],18) ^ (words[i-15] >> 3);
            std::uint32_t s1 = rotateRight(words[i-2],17) ^ rotateRight(words[i-2],19) ^ (words[i-2] >> 10);
            words[i] = words[i-16] + s0 + words[i-7] + s1;
        }
        std::uint32_t a=state_[0],b=state_[1],c=state_[2],d=state_[3];
        std::uint32_t e=state_[4],f=state_[5],g=state_[6],h=state_[7];
        for (int i=0;i<64;++i) {
            std::uint32_t s1=rotateRight(e,6)^rotateRight(e,11)^rotateRight(e,25);
            std::uint32_t ch=(e&f)^((~e)&g);
            std::uint32_t t1=h+s1+ch+k[i]+words[i];
            std::uint32_t s0=rotateRight(a,2)^rotateRight(a,13)^rotateRight(a,22);
            std::uint32_t maj=(a&b)^(a&c)^(b&c);
            std::uint32_t t2=s0+maj;
            h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        state_[0]+=a; state_[1]+=b; state_[2]+=c; state_[3]+=d;
        state_[4]+=e; state_[5]+=f; state_[6]+=g; state_[7]+=h;
    }

    std::array<std::uint32_t,8> state_;
    unsigned char buffer_[64]{};
    std::size_t bufferSize_=0;
    std::uint64_t totalSize_=0;
};

std::string sha256Hex(const void* data, std::size_t length);

struct SharingDevice {
    std::string id;
    std::string name;
    std::string platform;
    std::string address;
    std::uint16_t transferPort = 47778;
    std::string fingerprint;
    std::uint64_t lastSeenMs = 0;
    // True for the deunic_lan_peer test harness (announces kind "test" and/or
    // a "*-test" platform). Real apps ignore test peers unless the host
    // explicitly opts in with setAcceptTestPeers(true), so a leftover test
    // process can never masquerade as a user's device on the LAN.
    bool testPeer = false;
};

// Strictly parses one DEUNIC1 discovery datagram. Returns std::nullopt for
// anything malformed (wrong version, bad port, non-SHA-256 fingerprint,
// empty/invalid id, name or platform) so stray UDP traffic and truncated
// or spoofed announcements never become phantom devices.
std::optional<SharingDevice> parseDiscoveryAnnouncement(std::string_view payload);

enum class TransferStatus {
    Pending,
    WaitingForApproval,
    Preparing,
    Transferring,
    Completed,
    Failed,
    Cancelled
};

struct TransferItem {
    std::string relativePath;
    std::uint64_t size = 0;
    bool directory = false;
};

struct TransferSourceItem {
    TransferItem item;
    std::filesystem::path source;
};

struct TransferProgress {
    std::string transferId;
    std::string groupId;
    std::string peerId;
    std::string peerName;
    bool outgoing = true;
    TransferStatus status = TransferStatus::Pending;
    std::uint64_t totalBytes = 0;
    std::uint64_t transferredBytes = 0;
    double bytesPerSecond = 0.0;
    double etaSeconds = -1.0;
    std::string currentItem;
    std::string error;
};

class LanDiscovery {
public:
    using DeviceCallback = std::function<void(const SharingDevice&)>;
    using DevicesChangedCallback = std::function<void()>;

    explicit LanDiscovery(std::uint16_t port = 47777);
    ~LanDiscovery();

    LanDiscovery(const LanDiscovery&) = delete;
    LanDiscovery& operator=(const LanDiscovery&) = delete;

    void start(const std::string& deviceId,
               const std::string& deviceName,
               const std::string& platform,
               std::uint16_t transferPort = 47778,
               const std::string& fingerprint = {});
    void stop();
    std::vector<SharingDevice> devices() const;
    std::optional<SharingDevice> findDevice(const std::string& deviceId) const;
    void setOnDevicesChanged(DevicesChangedCallback callback);
    // Real apps leave both at false: they neither announce as test peers nor
    // list them. deunic_lan_peer enables both so test processes can find
    // each other while staying invisible to production apps.
    void setAcceptTestPeers(bool accept) { acceptTestPeers_ = accept; }
    void setAnnounceAsTestPeer(bool announce) { announceTestPeer_ = announce; }

private:
    void discoveryLoop();
    bool sendDatagram(const std::string& payload,
                      const std::string& address,
                      std::uint16_t port,
                      const std::string& localAddress = {});

    std::uint16_t port_;
    std::string deviceId_;
    std::string deviceName_;
    std::string platform_;
    std::uint16_t transferPort_ = 47778;
    std::string fingerprint_;
    std::atomic<bool> running_{false};
    std::atomic<bool> acceptTestPeers_{false};
    std::atomic<bool> announceTestPeer_{false};
    std::vector<std::thread> threads_;
    mutable std::mutex mutex_;
    mutable std::mutex callbackMutex_;
    DevicesChangedCallback onDevicesChanged_;
    std::unordered_map<std::string, SharingDevice> devices_;
};

class TransferPathValidator {
public:
    static bool validateRelativePath(std::string_view path);
    static std::string sanitizeRelativePath(std::string_view path);
};

std::uint64_t transferItemSize(const std::filesystem::path& path);
std::vector<TransferItem> buildTransferManifest(
    const std::vector<std::filesystem::path>& selectedPaths);
std::vector<TransferSourceItem> buildTransferSources(
    const std::vector<std::filesystem::path>& selectedPaths);
std::uint64_t manifestSize(const std::vector<TransferItem>& manifest);

std::string sha256File(const std::filesystem::path& path);
std::string sanitizeDiscoveryField(std::string_view value);

} // namespace deunic

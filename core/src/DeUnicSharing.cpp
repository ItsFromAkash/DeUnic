#include "DeUnicSharing.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <thread>
#include <unordered_set>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
using socket_t = SOCKET;
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
#endif

namespace deunic {
namespace {

constexpr const char* kDiscoveryGroup = "239.255.80.85";
constexpr std::uint64_t kAnnounceMs = 3000;
constexpr std::uint64_t kScanMs = 12000;
// Devices announce every 3s, so 15s tolerates several lost datagrams on a
// congested Wi-Fi network while still removing a closed app from every
// peer's list within seconds instead of half a minute.
constexpr std::uint64_t kStaleMs = 15000;

std::uint64_t nowMs() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

void closeSocket(socket_t socket) {
#if defined(_WIN32)
    closesocket(socket);
#else
    ::close(socket);
#endif
}

#if defined(_WIN32)
struct WsaGuard {
    WsaGuard() { WSADATA data{}; WSAStartup(MAKEWORD(2, 2), &data); }
    ~WsaGuard() { WSACleanup(); }
};
#endif

bool socketValid(socket_t value) {
#if defined(_WIN32)
    return value != INVALID_SOCKET;
#else
    return value >= 0;
#endif
}

struct LocalInterface {
    std::string address;
    std::uint32_t address4 = 0;
    std::uint32_t mask4 = 0xffffff00u;
};

std::string ipv4ToString(std::uint32_t hostOrder) {
    char buffer[INET_ADDRSTRLEN]{};
    in_addr addr{};
    addr.s_addr = htonl(hostOrder);
    inet_ntop(AF_INET, &addr, buffer, sizeof(buffer));
    return buffer;
}

std::vector<LocalInterface> localInterfaces() {
    std::vector<LocalInterface> result;
    auto addInterface = [&](std::uint32_t address4, std::uint32_t mask4) {
        if (address4 == 0 || (address4 >> 24) == 127) return;
        for (const auto& existing : result)
            if (existing.address4 == address4) return;
        LocalInterface iface;
        iface.address4 = address4;
        iface.mask4 = mask4 == 0 ? 0xffffff00u : mask4;
        iface.address = ipv4ToString(address4);
        if (!iface.address.empty()) result.push_back(std::move(iface));
    };
#if defined(_WIN32)
    ULONG size = 0;
    if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_MULTICAST, nullptr, nullptr, &size) != ERROR_BUFFER_OVERFLOW ||
        size == 0) {
        return result;
    }
    std::vector<unsigned char> buffer(size);
    auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_MULTICAST, nullptr, adapters, &size) != ERROR_SUCCESS)
        return result;
    for (auto* adapter = adapters; adapter; adapter = adapter->Next) {
        if ((adapter->Flags & IP_ADAPTER_LOOPBACK) != 0) continue;
        for (auto* unicast = adapter->UnicastAddresses; unicast; unicast = unicast->Next) {
            if (unicast->Address.lpSockaddr == nullptr) continue;
            auto* ipv4 = reinterpret_cast<sockaddr_in*>(unicast->Address.lpSockaddr);
            if (ipv4->sin_family != AF_INET) continue;
            std::uint32_t mask4 = 0xffffff00u;
            if (unicast->OnLinkPrefixLength > 0 && unicast->OnLinkPrefixLength <= 32) {
                const auto prefix = static_cast<std::uint32_t>(unicast->OnLinkPrefixLength);
                mask4 = prefix == 32 ? 0xffffffffu : (0xffffffffu << (32 - prefix));
            }
            addInterface(ntohl(ipv4->sin_addr.s_addr), mask4);
        }
    }
#else
    ifaddrs* addresses = nullptr;
    if (getifaddrs(&addresses) != 0 || addresses == nullptr) return result;
    for (ifaddrs* entry = addresses; entry; entry = entry->ifa_next) {
        if (entry->ifa_addr == nullptr || entry->ifa_netmask == nullptr) continue;
        if ((entry->ifa_flags & IFF_UP) == 0 || (entry->ifa_flags & IFF_LOOPBACK) != 0) continue;
        if (entry->ifa_addr->sa_family != AF_INET) continue;
        const auto* addr = reinterpret_cast<sockaddr_in*>(entry->ifa_addr);
        const auto* mask = reinterpret_cast<sockaddr_in*>(entry->ifa_netmask);
        addInterface(ntohl(addr->sin_addr.s_addr), ntohl(mask->sin_addr.s_addr));
    }
    freeifaddrs(addresses);
#endif
    return result;
}

bool sendOnSocket(socket_t socketId, const std::string& payload, const std::string& address,
                  std::uint16_t port) {
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(port);
    if (inet_pton(AF_INET, address.c_str(), &target.sin_addr) != 1) return false;
    return sendto(socketId, payload.c_str(), static_cast<int>(payload.size()), 0,
                  reinterpret_cast<sockaddr*>(&target), sizeof(target)) >= 0;
}

std::string safeBaseName(const std::filesystem::path& path) {
    const auto name = path.filename().string();
    return name.empty() ? "item" : name;
}

bool isValidFingerprint(std::string_view value) {
    if (value.size() != 64) return false;
    for (const char c : value) {
        const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                         (c >= 'A' && c <= 'F');
        if (!hex) return false;
    }
    return true;
}

bool isValidDeviceId(std::string_view value) {
    if (value.empty() || value.size() > 128) return false;
    for (const char c : value) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                        c == '.' || c == ':';
        if (!ok) return false;
    }
    return true;
}

bool parseTransferPort(std::string_view value, std::uint16_t& port) {
    if (value.empty() || value.size() > 5) return false;
    std::uint32_t parsed = 0;
    for (const char c : value) {
        if (c < '0' || c > '9') return false;
        parsed = parsed * 10 + static_cast<std::uint32_t>(c - '0');
    }
    if (parsed == 0 || parsed > 65535) return false;
    port = static_cast<std::uint16_t>(parsed);
    return true;
}

bool isTestPlatform(std::string_view platform) {
    return platform.size() >= 5 &&
           platform.substr(platform.size() - 5) == "-test";
}

std::string uniqueRootName(const std::string& base,
                           std::unordered_set<std::string>& used) {
    if (used.insert(base).second) return base;
    for (int i = 2;; ++i) {
        std::string candidate = base + " (" + std::to_string(i) + ")";
        if (used.insert(candidate).second) return candidate;
    }
}

} // namespace

std::string sha256Hex(const void* data, std::size_t length) {
    Sha256 sha;
    sha.update(data, length);
    return sha.finish();
}

std::string sanitizeDiscoveryField(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (unsigned char character : value) {
        if (character == '|' || character < 0x20) continue;
        result.push_back(static_cast<char>(character));
    }
    while (!result.empty() && result.front() == ' ') result.erase(result.begin());
    while (!result.empty() && result.back() == ' ') result.pop_back();
    if (result.size() > 128) result.resize(128);
    return result;
}

std::optional<SharingDevice> parseDiscoveryAnnouncement(std::string_view payload) {
    std::vector<std::string> fields;
    std::string field;
    std::istringstream input{std::string(payload)};
    while (std::getline(input, field, '|')) fields.push_back(field);
    // DEUNIC1|id|name|platform|transferPort|fingerprint[|kind]
    if (fields.size() < 6 || fields.size() > 7 || fields[0] != "DEUNIC1")
        return std::nullopt;

    SharingDevice device;
    device.id = sanitizeDiscoveryField(fields[1]);
    device.name = sanitizeDiscoveryField(fields[2]);
    device.platform = sanitizeDiscoveryField(fields[3]);
    device.fingerprint = sanitizeDiscoveryField(fields[5]);
    if (!isValidDeviceId(device.id) || device.name.empty() ||
        device.platform.empty() || !isValidFingerprint(device.fingerprint) ||
        !parseTransferPort(fields[4], device.transferPort))
        return std::nullopt;

    const std::string kind =
        fields.size() >= 7 ? sanitizeDiscoveryField(fields[6]) : "";
    device.testPeer = kind == "test" || isTestPlatform(device.platform);
    return device;
}

LanDiscovery::LanDiscovery(std::uint16_t port) : port_(port) {}

LanDiscovery::~LanDiscovery() { stop(); }

void LanDiscovery::start(const std::string& deviceId,
                         const std::string& deviceName,
                         const std::string& platform,
                         std::uint16_t transferPort,
                         const std::string& fingerprint) {
    if (running_) return;
#if defined(_WIN32)
    static WsaGuard wsa;
#endif
    deviceId_ = sanitizeDiscoveryField(deviceId);
    deviceName_ = sanitizeDiscoveryField(deviceName);
    platform_ = sanitizeDiscoveryField(platform);
    fingerprint_ = sanitizeDiscoveryField(fingerprint);
    transferPort_ = transferPort;
    running_ = true;
    threads_.emplace_back([this]{ discoveryLoop(); });
}

void LanDiscovery::stop() {
    running_ = false;
    for (auto& thread: threads_) if (thread.joinable()) thread.join();
    threads_.clear();
}

void LanDiscovery::setOnDevicesChanged(DevicesChangedCallback callback) {
    std::lock_guard<std::mutex> lock(callbackMutex_);
    onDevicesChanged_ = std::move(callback);
}

std::vector<SharingDevice> LanDiscovery::devices() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<SharingDevice> result;
    const auto now = nowMs();
    const std::uint64_t cutoff = now >= kStaleMs ? now - kStaleMs : 0;
    for (const auto& [id, device]: devices_)
        if (device.lastSeenMs >= cutoff &&
            (acceptTestPeers_ || !device.testPeer))
            result.push_back(device);
    std::sort(result.begin(), result.end(),
              [](const SharingDevice& a, const SharingDevice& b) { return a.name < b.name; });
    return result;
}

std::optional<SharingDevice> LanDiscovery::findDevice(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto found = devices_.find(deviceId);
    const auto now = nowMs();
    const std::uint64_t cutoff = now >= kStaleMs ? now - kStaleMs : 0;
    if (found == devices_.end() || found->second.lastSeenMs < cutoff ||
        (found->second.testPeer && !acceptTestPeers_))
        return std::nullopt;
    return found->second;
}

bool LanDiscovery::sendDatagram(const std::string& payload,
                                const std::string& address,
                                std::uint16_t port,
                                const std::string& localAddress) {
    socket_t socketId = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (!socketValid(socketId)) return false;
    int broadcast = 1;
    setsockopt(socketId, SOL_SOCKET, SO_BROADCAST,
               reinterpret_cast<const char*>(&broadcast), sizeof(broadcast));
    unsigned char multicastTtl = 1;
    setsockopt(socketId, IPPROTO_IP, IP_MULTICAST_TTL,
               reinterpret_cast<const char*>(&multicastTtl), sizeof(multicastTtl));
    if (!localAddress.empty()) {
        // Pinning the send socket to one LAN interface is what makes
        // announcements leave over Wi-Fi instead of a VPN/virtual adapter,
        // and makes the peer's unicast scan replies come back to us.
        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_port = htons(0);
        if (inet_pton(AF_INET, localAddress.c_str(), &local.sin_addr) == 1) {
            bind(socketId, reinterpret_cast<sockaddr*>(&local), sizeof(local));
            in_addr iface{};
            iface.s_addr = local.sin_addr.s_addr;
            setsockopt(socketId, IPPROTO_IP, IP_MULTICAST_IF,
                       reinterpret_cast<const char*>(&iface), sizeof(iface));
        }
    }
    const bool sent = sendOnSocket(socketId, payload, address, port);
    closeSocket(socketId);
    return sent;
}

void LanDiscovery::discoveryLoop() {
    socket_t socketId = static_cast<socket_t>(-1);
    // Retry binding instead of dying silently: a transient failure (another
    // instance still shutting down, interface not up yet at launch) used to
    // leave discovery dead for the whole session while the app looked fine.
    while (running_) {
        socketId = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (!socketValid(socketId)) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        int reuse = 1;
        setsockopt(socketId, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#if defined(SO_REUSEPORT)
        setsockopt(socketId, SOL_SOCKET, SO_REUSEPORT,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#endif
        sockaddr_in bindAddress{};
        bindAddress.sin_family = AF_INET;
        bindAddress.sin_addr.s_addr = htonl(INADDR_ANY);
        bindAddress.sin_port = htons(port_);
        if (bind(socketId, reinterpret_cast<sockaddr*>(&bindAddress), sizeof(bindAddress)) == 0)
            break;
        closeSocket(socketId);
        socketId = static_cast<socket_t>(-1);
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    if (!socketValid(socketId)) return;

    // Join the group on every LAN interface. INADDR_ANY alone joins only the
    // default-route interface, which is wrong on dual-homed desktops.
    // Interfaces are re-checked on every announcement round below, so a
    // Wi-Fi reconnect or DHCP re-address recovers automatically.
    std::unordered_set<std::string> joinedInterfaces;
    {
        ip_mreq group{};
        inet_pton(AF_INET, kDiscoveryGroup, &group.imr_multiaddr);
        group.imr_interface.s_addr = htonl(INADDR_ANY);
        setsockopt(socketId, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                   reinterpret_cast<const char*>(&group), sizeof(group));
        for (const auto& iface : localInterfaces()) {
            ip_mreq perInterface{};
            inet_pton(AF_INET, kDiscoveryGroup, &perInterface.imr_multiaddr);
            inet_pton(AF_INET, iface.address.c_str(), &perInterface.imr_interface);
            if (setsockopt(socketId, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                           reinterpret_cast<const char*>(&perInterface),
                           sizeof(perInterface)) == 0)
                joinedInterfaces.insert(iface.address);
        }
    }

    fd_set readSet{};
    timeval timeout{};
    std::uint64_t lastAnnounce = 0;
    std::uint64_t lastScan = 0;
    while (running_) {
        const std::uint64_t now = nowMs();
        bool removed = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const std::uint64_t cutoff = now >= kStaleMs ? now - kStaleMs : 0;
            for (auto it = devices_.begin(); it != devices_.end();) {
                if (it->second.lastSeenMs < cutoff) {
                    it = devices_.erase(it);
                    removed = true;
                } else {
                    ++it;
                }
            }
        }
        if (removed) {
            DevicesChangedCallback callback;
            {
                std::lock_guard<std::mutex> lock(callbackMutex_);
                callback = onDevicesChanged_;
            }
            if (callback) callback();
        }
        if (now - lastAnnounce >= kAnnounceMs) {
            std::ostringstream payloadStream;
            payloadStream << "DEUNIC1|" << deviceId_ << '|' << deviceName_ << '|' << platform_
                          << '|' << transferPort_ << '|' << fingerprint_
                          << '|' << (announceTestPeer_ ? "test" : "app");
            const std::string payload = payloadStream.str();
            const auto interfaces = localInterfaces();
            for (const auto& iface : interfaces) {
                if (joinedInterfaces.count(iface.address) != 0) continue;
                ip_mreq perInterface{};
                inet_pton(AF_INET, kDiscoveryGroup, &perInterface.imr_multiaddr);
                inet_pton(AF_INET, iface.address.c_str(), &perInterface.imr_interface);
                if (setsockopt(socketId, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                               reinterpret_cast<const char*>(&perInterface),
                               sizeof(perInterface)) == 0)
                    joinedInterfaces.insert(iface.address);
            }
            if (interfaces.empty()) {
                sendDatagram(payload, "255.255.255.255", port_);
                sendDatagram(payload, kDiscoveryGroup, port_);
            } else {
                for (const auto& iface : interfaces) {
                    const std::uint32_t broadcast =
                        iface.address4 | ~iface.mask4;
                    sendDatagram(payload, ipv4ToString(broadcast), port_, iface.address);
                    sendDatagram(payload, kDiscoveryGroup, port_, iface.address);
                }
                sendDatagram(payload, "255.255.255.255", port_);
            }
            lastAnnounce = now;
        }
        if (now - lastScan >= kScanMs) {
            // Unicast subnet-scan fallback: many routers/APs drop broadcast
            // and multicast between clients, but still route a datagram sent
            // directly to a peer's address. The peer hears our announcement
            // (source address filled in by recvfrom) and appears in its list;
            // its own announcements do the same for us.
            std::ostringstream payloadStream;
            payloadStream << "DEUNIC1|" << deviceId_ << '|' << deviceName_ << '|' << platform_
                          << '|' << transferPort_ << '|' << fingerprint_
                          << '|' << (announceTestPeer_ ? "test" : "app");
            const std::string payload = payloadStream.str();
            std::unordered_set<std::string> scanned;
            for (const auto& iface : localInterfaces()) {
                socket_t scanSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
                if (!socketValid(scanSocket)) continue;
                int broadcastOn = 1;
                setsockopt(scanSocket, SOL_SOCKET, SO_BROADCAST,
                           reinterpret_cast<const char*>(&broadcastOn), sizeof(broadcastOn));
                sockaddr_in local{};
                local.sin_family = AF_INET;
                if (inet_pton(AF_INET, iface.address.c_str(), &local.sin_addr) == 1)
                    bind(scanSocket, reinterpret_cast<sockaddr*>(&local), sizeof(local));
                const std::uint32_t network = iface.address4 & 0xffffff00u;
                for (std::uint32_t host = 1; host <= 254; ++host) {
                    const std::uint32_t candidate = network | host;
                    if (candidate == iface.address4) continue;
                    const std::string target = ipv4ToString(candidate);
                    if (!scanned.insert(target).second) continue;
                    sendOnSocket(scanSocket, payload, target, port_);
                }
                closeSocket(scanSocket);
            }
            lastScan = now;
        }

        FD_ZERO(&readSet);
        FD_SET(socketId, &readSet);
        timeout.tv_sec = 0;
        timeout.tv_usec = 250000;
#if defined(_WIN32)
        if (select(0, &readSet, nullptr, nullptr, &timeout) <= 0) continue;
#else
        if (select(static_cast<int>(socketId) + 1, &readSet, nullptr, nullptr, &timeout) <= 0) continue;
#endif

        char buffer[2048]{};
        sockaddr_in source{};
#if defined(_WIN32)
        int sourceSize = sizeof(source);
#else
        socklen_t sourceSize = sizeof(source);
#endif
        const int received = recvfrom(socketId, buffer, sizeof(buffer) - 1, 0,
                                    reinterpret_cast<sockaddr*>(&source), &sourceSize);
        if (received <= 0) continue;
        std::string payload(buffer, static_cast<std::size_t>(received));
        auto parsed = parseDiscoveryAnnouncement(payload);
        if (!parsed || parsed->id == deviceId_) continue;
        if (parsed->testPeer && !acceptTestPeers_) {
            // Never list test harness peers in a real app, and drop any
            // stale entry if one somehow got in before this filter existed.
            bool erased = false;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                erased = devices_.erase(parsed->id) != 0;
            }
            if (erased) {
                DevicesChangedCallback callback;
                {
                    std::lock_guard<std::mutex> lock(callbackMutex_);
                    callback = onDevicesChanged_;
                }
                if (callback) callback();
            }
            continue;
        }
        char addressBuffer[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &source.sin_addr, addressBuffer, sizeof(addressBuffer));
        SharingDevice device = std::move(*parsed);
        device.address = addressBuffer;
        device.lastSeenMs = nowMs();
        const std::string id = device.id;

        bool changed = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto existing = devices_.find(id);
            if (existing == devices_.end()) {
                changed = true;
            } else {
                const auto& old = existing->second;
                changed = old.name != device.name || old.platform != device.platform ||
                          old.address != device.address ||
                          old.transferPort != device.transferPort ||
                          old.testPeer != device.testPeer ||
                          old.fingerprint != device.fingerprint;
            }
            devices_[id] = std::move(device);
        }
        if (changed) {
            DevicesChangedCallback callback;
            {
                std::lock_guard<std::mutex> lock(callbackMutex_);
                callback = onDevicesChanged_;
            }
            if (callback) callback();
        }
    }
    closeSocket(socketId);
}

bool TransferPathValidator::validateRelativePath(std::string_view path) {
    if (path.empty() || path.size() > 4096) return false;
    if (path[0] == '/' || path[0] == '\\') return false;
    if (path.size() >= 2 && path[1] == ':') return false;
    std::filesystem::path value{std::string(path)};
    if (value.is_absolute()) return false;
    for (const auto& part: value) {
        const std::string component = part.string();
        if (component == ".." || component == "." || component.empty()) return false;
        if (component.find('\0') != std::string::npos) return false;
        if (component.find(':') != std::string::npos) return false;
    }
    return true;
}

std::string TransferPathValidator::sanitizeRelativePath(std::string_view path) {
    std::string result;
    for (unsigned char character: std::string(path)) {
        if (character == '/' || character == '\\') {
            if (!result.empty() && result.back() != '/') result.push_back('/');
        } else if (character < 32 || character == '|' || character == ':') {
            result.push_back('_');
        } else {
            result.push_back(static_cast<char>(character));
        }
    }
    while (!result.empty() && result.front() == '/') result.erase(result.begin());
    if (!validateRelativePath(result)) return {};
    return result;
}

std::uint64_t transferItemSize(const std::filesystem::path& path) {
    std::error_code error;
    if (!exists(path, error) || is_symlink(path, error)) return 0;
    if (is_directory(path, error)) {
        std::uint64_t size = 0;
        for (const auto& entry: std::filesystem::recursive_directory_iterator(path, error)) {
            if (error) break;
            if (!entry.is_symlink() && entry.is_regular_file(error))
                size += entry.file_size(error);
        }
        return size;
    }
    if (is_regular_file(path, error)) return file_size(path, error);
    return 0;
}

std::vector<TransferSourceItem> buildTransferSources(
    const std::vector<std::filesystem::path>& selectedPaths) {
    std::vector<TransferSourceItem> result;
    std::unordered_set<std::string> usedRoots;
    for (const auto& selected: selectedPaths) {
        std::error_code error;
        if (!exists(selected, error) || is_symlink(selected, error)) continue;
        if (is_directory(selected, error)) {
            const std::string root = uniqueRootName(safeBaseName(selected), usedRoots);
            if (!TransferPathValidator::validateRelativePath(root)) continue;
            TransferSourceItem rootItem;
            rootItem.item.relativePath = root;
            rootItem.item.directory = true;
            rootItem.source = selected;
            result.push_back(rootItem);
            for (const auto& entry: std::filesystem::recursive_directory_iterator(selected, error)) {
                if (error || entry.is_symlink()) continue;
                std::string relative = std::filesystem::relative(entry.path(), selected, error).generic_string();
                if (!TransferPathValidator::validateRelativePath(root + "/" + relative)) continue;
                TransferSourceItem item;
                item.item.relativePath = root + "/" + relative;
                item.source = entry.path();
                if (entry.is_directory(error)) {
                    item.item.directory = true;
                } else if (entry.is_regular_file(error)) {
                    item.item.size = entry.file_size(error);
                } else {
                    continue;
                }
                result.push_back(std::move(item));
            }
            error.clear();
        } else if (is_regular_file(selected, error)) {
            TransferSourceItem item;
            item.item.relativePath = uniqueRootName(safeBaseName(selected), usedRoots);
            item.item.size = file_size(selected, error);
            item.source = selected;
            if (TransferPathValidator::validateRelativePath(item.item.relativePath))
                result.push_back(std::move(item));
        }
    }
    return result;
}

std::vector<TransferItem> buildTransferManifest(
    const std::vector<std::filesystem::path>& selectedPaths) {
    std::vector<TransferItem> result;
    for (const auto& source: buildTransferSources(selectedPaths))
        result.push_back(source.item);
    return result;
}

std::uint64_t manifestSize(const std::vector<TransferItem>& manifest) {
    std::uint64_t result = 0;
    for (const auto& item: manifest) if (!item.directory) result += item.size;
    return result;
}

std::string sha256File(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return {};
    Sha256 sha;
    std::array<char, 64 * 1024> buffer{};
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto count = input.gcount();
        if (count > 0) sha.update(reinterpret_cast<const unsigned char*>(buffer.data()),
                                static_cast<std::size_t>(count));
    }
    if (input.bad()) return {};
    return sha.finish();
}

} // namespace deunic

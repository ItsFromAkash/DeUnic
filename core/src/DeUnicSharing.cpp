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
using socket_t = SOCKET;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
#endif

namespace deunic {
namespace {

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

std::string safeBaseName(const std::filesystem::path& path) {
    const auto name = path.filename().string();
    return name.empty() ? "item" : name;
}

void splitDiscovery(const std::string& payload,
                    std::string& id,
                    std::string& name,
                    std::string& platform,
                    std::uint16_t& transferPort,
                    std::string& fingerprint) {
    std::vector<std::string> fields;
    std::string field;
    std::istringstream input(payload);
    while (std::getline(input, field, '|')) fields.push_back(field);
    if (fields.size() >= 5 && fields[0] == "DEUNIC1") {
        id = fields[1];
        name = fields[2];
        platform = fields[3];
        transferPort = static_cast<std::uint16_t>(std::strtoul(fields[4].c_str(), nullptr, 10));
        if (fields.size() >= 6) fingerprint = fields[5];
    }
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
    const std::uint64_t cutoff = now >= 15000 ? now - 15000 : 0;
    for (const auto& [id, device]: devices_)
        if (device.lastSeenMs >= cutoff) result.push_back(device);
    std::sort(result.begin(), result.end(),
              [](const SharingDevice& a, const SharingDevice& b) { return a.name < b.name; });
    return result;
}

std::optional<SharingDevice> LanDiscovery::findDevice(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto found = devices_.find(deviceId);
    if (found == devices_.end()) return std::nullopt;
    return found->second;
}

bool LanDiscovery::sendDatagram(const std::string& payload,
                                const std::string& address,
                                std::uint16_t port) {
    socket_t socketId = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socketId == socket_t(-1)) return false;
#if defined(_WIN32)
    if (socketId == INVALID_SOCKET) return false;
#endif
    int broadcast = 1;
    setsockopt(socketId, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&broadcast), sizeof(broadcast));
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &target.sin_addr);
    const bool sent = sendto(socketId, payload.c_str(), static_cast<int>(payload.size()), 0,
                           reinterpret_cast<sockaddr*>(&target), sizeof(target)) >= 0;
    closeSocket(socketId);
    return sent;
}

void LanDiscovery::discoveryLoop() {
    socket_t socketId = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#if defined(_WIN32)
    if (socketId == INVALID_SOCKET) return;
#else
    if (socketId < 0) return;
#endif
    int reuse = 1;
    setsockopt(socketId, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#if defined(SO_REUSEPORT)
    setsockopt(socketId, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#endif
    sockaddr_in bindAddress{};
    bindAddress.sin_family = AF_INET;
    bindAddress.sin_addr.s_addr = htonl(INADDR_ANY);
    bindAddress.sin_port = htons(port_);
    if (bind(socketId, reinterpret_cast<sockaddr*>(&bindAddress), sizeof(bindAddress)) < 0) {
        closeSocket(socketId);
        return;
    }

    ip_mreq group{};
    inet_pton(AF_INET, "239.255.80.85", &group.imr_multiaddr);
    group.imr_interface.s_addr = htonl(INADDR_ANY);
    setsockopt(socketId, IPPROTO_IP, IP_ADD_MEMBERSHIP, reinterpret_cast<const char*>(&group), sizeof(group));

    fd_set readSet{};
    timeval timeout{};
    std::uint64_t lastAnnounce = 0;
    while (running_) {
        const std::uint64_t now = nowMs();
        if (now - lastAnnounce >= 5000) {
            std::ostringstream payload;
            payload << "DEUNIC1|" << deviceId_ << '|' << deviceName_ << '|' << platform_
                    << '|' << transferPort_ << '|' << fingerprint_;
            sendDatagram(payload.str(), "255.255.255.255", port_);
            sendDatagram(payload.str(), "239.255.80.85", port_);
            lastAnnounce = now;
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
        std::string id, name, platform, fingerprint;
        std::uint16_t transferPort = 47778;
        splitDiscovery(payload, id, name, platform, transferPort, fingerprint);
        id = sanitizeDiscoveryField(id);
        if (id.empty() || id == deviceId_ || id.size() > 128) continue;
        name = sanitizeDiscoveryField(name);
        platform = sanitizeDiscoveryField(platform);
        fingerprint = sanitizeDiscoveryField(fingerprint);
        char addressBuffer[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &source.sin_addr, addressBuffer, sizeof(addressBuffer));
        SharingDevice device;
        device.id = id;
        device.name = name.empty() ? id : name;
        device.platform = platform.empty() ? "Unknown" : platform;
        device.address = addressBuffer;
        device.transferPort = transferPort;
        device.fingerprint = fingerprint;
        device.lastSeenMs = nowMs();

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
    return sha.finish();
}

} // namespace deunic

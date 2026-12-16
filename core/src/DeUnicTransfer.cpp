#include "DeUnicTransfer.h"

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <unordered_set>
#include <utility>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#if defined(__ANDROID__)
#include <android/log.h>
#endif

namespace deunic {
namespace {

using Sock = std::intptr_t;
constexpr Sock kInvalidSocket = -1;

std::uint64_t nowMs() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::string sslErrText() {
    const unsigned long err = ERR_get_error();
    if (err == 0) return "no-ssl-error";
    char buffer[256];
    ERR_error_string_n(err, buffer, sizeof(buffer));
    return buffer;
}

Sock toSock(std::intptr_t value) { return value; }

void closeSock(Sock s) {
    if (s == kInvalidSocket) return;
#if defined(_WIN32)
    ::closesocket(static_cast<SOCKET>(s));
#else
    ::close(static_cast<int>(s));
#endif
}

void shutdownSock(Sock s) {
    if (s == kInvalidSocket) return;
#if defined(_WIN32)
    ::shutdown(static_cast<SOCKET>(s), SD_BOTH);
#else
    ::shutdown(static_cast<int>(s), SHUT_RDWR);
#endif
}

void setSockTimeout(Sock s, int millis) {
#if defined(_WIN32)
    DWORD timeout = static_cast<DWORD>(millis);
    ::setsockopt(static_cast<SOCKET>(s), SOL_SOCKET, SO_RCVTIMEO,
                 reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    ::setsockopt(static_cast<SOCKET>(s), SOL_SOCKET, SO_SNDTIMEO,
                 reinterpret_cast<const char*>(&timeout), sizeof(timeout));
#else
    timeval tv{};
    tv.tv_sec = millis / 1000;
    tv.tv_usec = (millis % 1000) * 1000;
    ::setsockopt(static_cast<int>(s), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    ::setsockopt(static_cast<int>(s), SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

Sock connectTcp(const std::string& host, std::uint16_t port, int timeoutMs) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* result = nullptr;
    const std::string portStr = std::to_string(port);
    if (::getaddrinfo(host.c_str(), portStr.c_str(), &hints, &result) != 0 || !result)
        return kInvalidSocket;
    Sock sock = kInvalidSocket;
    for (addrinfo* rp = result; rp && sock == kInvalidSocket; rp = rp->ai_next) {
#if defined(_WIN32)
        SOCKET raw = ::socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (raw == INVALID_SOCKET) continue;
        sock = static_cast<Sock>(raw);
#else
        int raw = ::socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (raw < 0) continue;
        sock = raw;
#endif
        int flags = -1;
#if !defined(_WIN32)
        flags = ::fcntl(static_cast<int>(sock), F_GETFL, 0);
        ::fcntl(static_cast<int>(sock), F_SETFL, flags | O_NONBLOCK);
#endif
#if defined(_WIN32)
        u_long mode = 1;
        ::ioctlsocket(static_cast<SOCKET>(sock), FIONBIO, &mode);
#endif
        int rc = ::connect(static_cast<
#if defined(_WIN32)
                SOCKET
#else
                int
#endif
                >(sock), rp->ai_addr, static_cast<int>(rp->ai_addrlen));
#if defined(_WIN32)
        const bool connecting = (rc == SOCKET_ERROR && ::WSAGetLastError() == WSAEWOULDBLOCK);
#else
        const bool connecting = (rc < 0 && errno == EINPROGRESS);
#endif
        if (rc != 0 && !connecting) {
            closeSock(sock);
            sock = kInvalidSocket;
            continue;
        }
        fd_set writeSet{};
        FD_ZERO(&writeSet);
        FD_SET(static_cast<
#if defined(_WIN32)
                SOCKET
#else
                int
#endif
                >(sock), &writeSet);
        timeval tv{};
        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;
#if defined(_WIN32)
        if (::select(0, nullptr, &writeSet, nullptr, &tv) <= 0) {
#else
        if (::select(static_cast<int>(sock) + 1, nullptr, &writeSet, nullptr, &tv) <= 0) {
#endif
            closeSock(sock);
            sock = kInvalidSocket;
            continue;
        }
        int optError = 0;
        socklen_t optLen = sizeof(optError);
#if defined(_WIN32)
        ::getsockopt(static_cast<SOCKET>(sock), SOL_SOCKET, SO_ERROR,
                     reinterpret_cast<char*>(&optError), &optLen);
#else
        ::getsockopt(static_cast<int>(sock), SOL_SOCKET, SO_ERROR, &optError, &optLen);
#endif
        if (optError != 0) {
            closeSock(sock);
            sock = kInvalidSocket;
            continue;
        }
#if !defined(_WIN32)
        ::fcntl(static_cast<int>(sock), F_SETFL, flags);
#endif
#if defined(_WIN32)
        u_long blockMode = 0;
        ::ioctlsocket(static_cast<SOCKET>(sock), FIONBIO, &blockMode);
#endif
    }
    ::freeaddrinfo(result);
    if (sock != kInvalidSocket) setSockTimeout(sock, 5000);
    return sock;
}

std::string randomHex(std::size_t bytes) {
    std::vector<unsigned char> buffer(bytes);
    if (RAND_bytes(buffer.data(), static_cast<int>(bytes)) != 1) {
        static std::atomic<std::uint64_t> counter{0};
        const auto seed = nowMs() ^ (++counter * 0x9e3779b97f4a7c15ULL);
        for (std::size_t i = 0; i < bytes; ++i)
            buffer[i] = static_cast<unsigned char>((seed >> ((i % 8) * 8)) + i * 31);
    }
    static constexpr char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes * 2);
    for (unsigned char byte : buffer) {
        out += hex[byte >> 4];
        out += hex[byte & 0x0f];
    }
    return out;
}

bool isPathWithin(const std::filesystem::path& base,
                  const std::filesystem::path& candidate) {
    const auto relative = candidate.lexically_relative(base);
    if (relative.empty() || relative.is_absolute()) return false;
    for (const auto& component : relative)
        if (component == "..") return false;
    return true;
}

std::string readWholeFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return {};
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

void writeWholeFile(const std::filesystem::path& path, const std::string& content) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << content;
}

// ---------------- minimal JSON ----------------

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool boolean = false;
    double number = 0;
    std::string str;
    std::vector<JsonValue> array;
    std::map<std::string, JsonValue> object;

    static JsonValue makeBool(bool v) { JsonValue j; j.type = Type::Bool; j.boolean = v; return j; }
    static JsonValue makeNumber(double v) { JsonValue j; j.type = Type::Number; j.number = v; return j; }
    static JsonValue makeString(std::string v) { JsonValue j; j.type = Type::String; j.str = std::move(v); return j; }
    static JsonValue makeArray() { JsonValue j; j.type = Type::Array; return j; }
    static JsonValue makeObject() { JsonValue j; j.type = Type::Object; return j; }

    const JsonValue* find(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        auto it = object.find(key);
        return it == object.end() ? nullptr : &it->second;
    }
    std::string asString(const std::string& fallback = {}) const {
        if (type == Type::String) return str;
        if (type == Type::Number) {
            std::ostringstream out;
            out << static_cast<std::uint64_t>(number);
            return out.str();
        }
        return fallback;
    }
    std::uint64_t asUint() const {
        return type == Type::Number ? static_cast<std::uint64_t>(number) : 0;
    }
    bool asBool(bool fallback = false) const {
        return type == Type::Bool ? boolean : fallback;
    }
};

void appendJsonEscaped(std::string& out, const std::string& value) {
    out += '"';
    static constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : value) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += hex[c >> 4];
                    out += hex[c & 0x0f];
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

std::string jsonSerialize(const JsonValue& value) {
    std::string out;
    switch (value.type) {
        case JsonValue::Type::Null: return "null";
        case JsonValue::Type::Bool: return value.boolean ? "true" : "false";
        case JsonValue::Type::Number: {
            if (value.number == static_cast<double>(static_cast<std::uint64_t>(value.number)))
                out = std::to_string(static_cast<std::uint64_t>(value.number));
            else {
                std::ostringstream stream;
                stream << value.number;
                out = stream.str();
            }
            return out;
        }
        case JsonValue::Type::String:
            appendJsonEscaped(out, value.str);
            return out;
        case JsonValue::Type::Array: {
            out += '[';
            for (std::size_t i = 0; i < value.array.size(); ++i) {
                if (i) out += ',';
                out += jsonSerialize(value.array[i]);
            }
            out += ']';
            return out;
        }
        case JsonValue::Type::Object: {
            out += '{';
            bool first = true;
            for (const auto& [key, item] : value.object) {
                if (!first) out += ',';
                first = false;
                appendJsonEscaped(out, key);
                out += ':';
                out += jsonSerialize(item);
            }
            out += '}';
            return out;
        }
    }
    return "null";
}

struct JsonParser {
    const char* p = nullptr;
    const char* end = nullptr;
    bool ok = true;

    void skipWs() {
        while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) ++p;
    }

    void appendUtf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    std::uint32_t parseHex4() {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            if (p >= end) { ok = false; return 0; }
            char c = *p++;
            value <<= 4;
            if (c >= '0' && c <= '9') value |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') value |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') value |= static_cast<std::uint32_t>(c - 'A' + 10);
            else ok = false;
        }
        return value;
    }

    JsonValue parseValue() {
        skipWs();
        if (p >= end) { ok = false; return {}; }
        char c = *p;
        if (c == '{') {
            ++p;
            JsonValue object = JsonValue::makeObject();
            skipWs();
            if (p < end && *p == '}') { ++p; return object; }
            while (true) {
                skipWs();
                JsonValue key = parseValue();
                if (key.type != JsonValue::Type::String) { ok = false; return object; }
                skipWs();
                if (p >= end || *p != ':') { ok = false; return object; }
                ++p;
                JsonValue value = parseValue();
                object.object[key.str] = std::move(value);
                skipWs();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == '}') { ++p; break; }
                ok = false;
                break;
            }
            return object;
        }
        if (c == '[') {
            ++p;
            JsonValue array = JsonValue::makeArray();
            skipWs();
            if (p < end && *p == ']') { ++p; return array; }
            while (true) {
                array.array.push_back(parseValue());
                skipWs();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == ']') { ++p; break; }
                ok = false;
                break;
            }
            return array;
        }
        if (c == '"') {
            ++p;
            std::string out;
            while (p < end && *p != '"') {
                char ch = *p++;
                if (ch == '\\') {
                    if (p >= end) { ok = false; break; }
                    char esc = *p++;
                    switch (esc) {
                        case '"': out += '"'; break;
                        case '\\': out += '\\'; break;
                        case '/': out += '/'; break;
                        case 'b': out += '\b'; break;
                        case 'f': out += '\f'; break;
                        case 'n': out += '\n'; break;
                        case 'r': out += '\r'; break;
                        case 't': out += '\t'; break;
                        case 'u': {
                            std::uint32_t cp = parseHex4();
                            if (cp >= 0xD800 && cp <= 0xDBFF && p + 1 < end && p[0] == '\\' && p[1] == 'u') {
                                p += 2;
                                std::uint32_t low = parseHex4();
                                if (low >= 0xDC00 && low <= 0xDFFF)
                                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                            }
                            appendUtf8(out, cp);
                            break;
                        }
                        default: ok = false; break;
                    }
                } else {
                    out += ch;
                }
            }
            if (p >= end) ok = false; else ++p;
            return JsonValue::makeString(std::move(out));
        }
        if (end - p >= 4 && std::strncmp(p, "true", 4) == 0) {
            p += 4;
            return JsonValue::makeBool(true);
        }
        if (end - p >= 5 && std::strncmp(p, "false", 5) == 0) {
            p += 5;
            return JsonValue::makeBool(false);
        }
        if (end - p >= 4 && std::strncmp(p, "null", 4) == 0) {
            p += 4;
            return {};
        }
        char* parseEnd = nullptr;
        double number = std::strtod(p, &parseEnd);
        if (parseEnd == p) {
            ok = false;
            return {};
        }
        p = parseEnd;
        return JsonValue::makeNumber(number);
    }
};

std::optional<JsonValue> parseJson(const std::string& text) {
    JsonParser parser{text.data(), text.data() + text.size(), true};
    JsonValue value = parser.parseValue();
    if (!parser.ok) return std::nullopt;
    return value;
}

std::string strField(const JsonValue& object, const char* key, const std::string& fallback = {}) {
    const JsonValue* value = object.find(key);
    return value ? value->asString(fallback) : fallback;
}

std::uint64_t uintField(const JsonValue& object, const char* key) {
    const JsonValue* value = object.find(key);
    return value ? value->asUint() : 0;
}

// ---------------- TLS helpers ----------------

std::string fingerprintOfCert(X509* cert) {
    if (!cert) return {};
    const int length = i2d_X509(cert, nullptr);
    if (length <= 0) return {};
    std::vector<unsigned char> der(static_cast<std::size_t>(length));
    unsigned char* cursor = der.data();
    if (i2d_X509(cert, &cursor) != length) return {};
    return sha256Hex(der.data(), der.size());
}

struct VerifyContext {
    PairingStore* store = nullptr;
    bool pairingMode = false;
    std::string capturedFingerprint;
};

int verifyCallback(int preverifyOk, X509_STORE_CTX* ctx) {
    (void)preverifyOk;
    auto* ssl = static_cast<SSL*>(X509_STORE_CTX_get_ex_data(ctx, SSL_get_ex_data_X509_STORE_CTX_idx()));
    if (!ssl) return 0;
    auto* verify = static_cast<VerifyContext*>(SSL_get_ex_data(ssl, 0));
    if (!verify) return 0;
    X509* cert = X509_STORE_CTX_get_current_cert(ctx);
    const int depth = X509_STORE_CTX_get_error_depth(ctx);
    if (depth == 0 && cert) {
        verify->capturedFingerprint = fingerprintOfCert(cert);
        if (verify->pairingMode) return 1;
        if (verify->store && verify->store->isTrustedFingerprint(verify->capturedFingerprint))
            return 1;
        return 0;
    }
    return 1;
}

struct TlsConnection {
    SSL_CTX* ctx = nullptr;
    SSL* ssl = nullptr;
    VerifyContext verify;
    ~TlsConnection() {
        if (ssl) SSL_free(ssl);
        if (ctx) SSL_CTX_free(ctx);
    }
    TlsConnection(const TlsConnection&) = delete;
    TlsConnection& operator=(const TlsConnection&) = delete;
    TlsConnection() = default;
};

bool loadOwnCert(SSL_CTX* ctx, const DeviceIdentity& identity) {
    if (SSL_CTX_use_certificate_file(ctx, identity.certPath.string().c_str(), SSL_FILETYPE_PEM) != 1)
        return false;
    if (SSL_CTX_use_PrivateKey_file(ctx, identity.keyPath.string().c_str(), SSL_FILETYPE_PEM) != 1)
        return false;
    return SSL_CTX_check_private_key(ctx) == 1;
}

std::unique_ptr<TlsConnection> makeClientTls(const DeviceIdentity& identity,
                                             PairingStore& store, bool pairingMode) {
    auto conn = std::make_unique<TlsConnection>();
    conn->verify.store = &store;
    conn->verify.pairingMode = pairingMode;
    conn->ctx = SSL_CTX_new(TLS_client_method());
    if (!conn->ctx) return nullptr;
    SSL_CTX_set_min_proto_version(conn->ctx, TLS1_2_VERSION);
    if (!loadOwnCert(conn->ctx, identity)) return nullptr;
    SSL_CTX_set_verify(conn->ctx, SSL_VERIFY_PEER, verifyCallback);
    SSL_CTX_set_ex_data(conn->ctx, 0, &conn->verify);
    conn->ssl = SSL_new(conn->ctx);
    if (!conn->ssl) return nullptr;
    SSL_set_ex_data(conn->ssl, 0, &conn->verify);
    return conn;
}

std::unique_ptr<TlsConnection> makeServerTls(const DeviceIdentity& identity,
                                             PairingStore& store, bool pairingMode) {
    auto conn = std::make_unique<TlsConnection>();
    conn->verify.store = &store;
    conn->verify.pairingMode = pairingMode;
    conn->ctx = SSL_CTX_new(TLS_server_method());
    if (!conn->ctx) return nullptr;
    SSL_CTX_set_min_proto_version(conn->ctx, TLS1_2_VERSION);
    if (!loadOwnCert(conn->ctx, identity)) return nullptr;
    SSL_CTX_set_verify(conn->ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, verifyCallback);
    SSL_CTX_set_ex_data(conn->ctx, 0, &conn->verify);
    conn->ssl = SSL_new(conn->ctx);
    if (!conn->ssl) return nullptr;
    SSL_set_ex_data(conn->ssl, 0, &conn->verify);
    return conn;
}

std::string peerFingerprint(TlsConnection& conn) {
    X509* cert = SSL_get_peer_certificate(conn.ssl);
    if (!cert) return {};
    std::string result = fingerprintOfCert(cert);
    X509_free(cert);
    return result;
}

// ---------------- framing ----------------

constexpr unsigned char kFrameControl = 1;
constexpr unsigned char kFrameData = 2;
constexpr std::size_t kMaxFramePayload = 64u * 1024u * 1024u;
constexpr std::size_t kChunkSize = 256u * 1024u;

bool sslWriteAll(SSL* ssl, const void* data, std::size_t length,
                 const std::atomic<bool>* cancelled) {
    const unsigned char* cursor = static_cast<const unsigned char*>(data);
    std::size_t remaining = length;
    while (remaining > 0) {
        if (cancelled && cancelled->load()) return false;
        int written = SSL_write(ssl, cursor, static_cast<int>(std::min<std::size_t>(remaining, 1u << 26)));
        if (written > 0) {
            cursor += written;
            remaining -= static_cast<std::size_t>(written);
            continue;
        }
        int err = SSL_get_error(ssl, written);
        if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) continue;
        return false;
    }
    return true;
}

bool sslReadAll(SSL* ssl, void* data, std::size_t length,
                const std::atomic<bool>* cancelled) {
    unsigned char* cursor = static_cast<unsigned char*>(data);
    std::size_t remaining = length;
    while (remaining > 0) {
        if (cancelled && cancelled->load()) return false;
        int received = SSL_read(ssl, cursor, static_cast<int>(std::min<std::size_t>(remaining, 1u << 26)));
        if (received > 0) {
            cursor += received;
            remaining -= static_cast<std::size_t>(received);
            continue;
        }
        int err = SSL_get_error(ssl, received);
        if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) continue;
        if (err == SSL_ERROR_ZERO_RETURN) return false;
        return false;
    }
    return true;
}

bool sendFrame(SSL* ssl, unsigned char type, const void* payload, std::size_t length,
               const std::atomic<bool>* cancelled) {
    if (length + 1 > kMaxFramePayload) return false;
    std::uint32_t total = static_cast<std::uint32_t>(length + 1);
    unsigned char header[5];
    header[0] = static_cast<unsigned char>((total >> 24) & 0xff);
    header[1] = static_cast<unsigned char>((total >> 16) & 0xff);
    header[2] = static_cast<unsigned char>((total >> 8) & 0xff);
    header[3] = static_cast<unsigned char>(total & 0xff);
    header[4] = type;
    if (!sslWriteAll(ssl, header, sizeof(header), cancelled)) return false;
    if (length > 0 && !sslWriteAll(ssl, payload, length, cancelled)) return false;
    return true;
}

bool sendControl(SSL* ssl, const JsonValue& message, const std::atomic<bool>* cancelled) {
    const std::string payload = jsonSerialize(message);
    return sendFrame(ssl, kFrameControl, payload.data(), payload.size(), cancelled);
}

struct ReceivedFrame {
    unsigned char type = 0;
    std::string payload;
};

JsonValue makeHello(const std::string& deviceId, const std::string& name,
                    const std::string& platform, const std::string& purpose,
                    std::uint16_t transferPort, const std::string& fingerprint) {
    JsonValue message = JsonValue::makeObject();
    message.object["type"] = JsonValue::makeString("hello");
    message.object["purpose"] = JsonValue::makeString(purpose);
    message.object["deviceId"] = JsonValue::makeString(deviceId);
    message.object["name"] = JsonValue::makeString(name);
    message.object["platform"] = JsonValue::makeString(platform);
    message.object["transferPort"] = JsonValue::makeNumber(transferPort);
    message.object["fingerprint"] = JsonValue::makeString(fingerprint);
    message.object["version"] = JsonValue::makeNumber(1);
    return message;
}

std::string statusName(TransferStatus status) {
    switch (status) {
        case TransferStatus::Pending: return "pending";
        case TransferStatus::WaitingForApproval: return "waiting_approval";
        case TransferStatus::Preparing: return "preparing";
        case TransferStatus::Transferring: return "transferring";
        case TransferStatus::Completed: return "completed";
        case TransferStatus::Failed: return "failed";
        case TransferStatus::Cancelled: return "cancelled";
    }
    return "pending";
}

JsonValue progressToJson(const TransferProgress& progress) {
    JsonValue root = JsonValue::makeObject();
    root.object["transferId"] = JsonValue::makeString(progress.transferId);
    root.object["groupId"] = JsonValue::makeString(progress.groupId);
    root.object["peerId"] = JsonValue::makeString(progress.peerId);
    root.object["peerName"] = JsonValue::makeString(progress.peerName);
    root.object["outgoing"] = JsonValue::makeBool(progress.outgoing);
    root.object["status"] = JsonValue::makeString(statusName(progress.status));
    root.object["totalBytes"] = JsonValue::makeNumber(static_cast<double>(progress.totalBytes));
    root.object["transferredBytes"] = JsonValue::makeNumber(static_cast<double>(progress.transferredBytes));
    root.object["bytesPerSecond"] = JsonValue::makeNumber(progress.bytesPerSecond);
    root.object["etaSeconds"] = JsonValue::makeNumber(progress.etaSeconds);
    root.object["currentItem"] = JsonValue::makeString(progress.currentItem);
    root.object["error"] = JsonValue::makeString(progress.error);
    return root;
}

JsonValue offerToJson(const IncomingOfferInfo& offer) {
    JsonValue root = JsonValue::makeObject();
    root.object["incomingId"] = JsonValue::makeString(offer.incomingId);
    root.object["transferId"] = JsonValue::makeString(offer.transferId);
    root.object["senderId"] = JsonValue::makeString(offer.senderId);
    root.object["senderName"] = JsonValue::makeString(offer.senderName);
    root.object["fingerprint"] = JsonValue::makeString(offer.fingerprint);
    root.object["totalBytes"] = JsonValue::makeNumber(static_cast<double>(offer.totalBytes));
    JsonValue items = JsonValue::makeArray();
    for (const auto& item : offer.items) {
        JsonValue entry = JsonValue::makeObject();
        entry.object["relativePath"] = JsonValue::makeString(item.relativePath);
        entry.object["size"] = JsonValue::makeNumber(static_cast<double>(item.size));
        entry.object["directory"] = JsonValue::makeBool(item.directory);
        items.array.push_back(std::move(entry));
    }
    root.object["items"] = std::move(items);
    return root;
}

JsonValue pairingToJson(const PairingRequestInfo& info) {
    JsonValue root = JsonValue::makeObject();
    root.object["incomingId"] = JsonValue::makeString(info.incomingId);
    root.object["peerId"] = JsonValue::makeString(info.peerId);
    root.object["peerName"] = JsonValue::makeString(info.peerName);
    root.object["fingerprint"] = JsonValue::makeString(info.fingerprint);
    root.object["code"] = JsonValue::makeString(info.code);
    root.object["outgoing"] = JsonValue::makeBool(info.outgoing);
    return root;
}

bool hashFileRange(const std::filesystem::path& path, std::uint64_t offset,
                   std::uint64_t length, Sha256& sha) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    if (offset > 0) input.seekg(static_cast<std::streamoff>(offset));
    std::array<char, 256 * 1024> buffer{};
    std::uint64_t remaining = length;
    while (remaining > 0) {
        const auto chunk = static_cast<std::streamsize>(std::min<std::uint64_t>(remaining, buffer.size()));
        input.read(buffer.data(), chunk);
        const auto count = input.gcount();
        if (count <= 0) return false;
        sha.update(buffer.data(), static_cast<std::size_t>(count));
        remaining -= static_cast<std::uint64_t>(count);
    }
    return true;
}

} // namespace

// ---------------- DeviceIdentity ----------------

DeviceIdentity DeviceIdentity::loadOrCreate(const std::filesystem::path& directory) {
    DeviceIdentity identity;
    identity.directory = directory;
    identity.keyPath = directory / "device.key";
    identity.certPath = directory / "device.crt";
    const auto idPath = directory / "device_id.txt";
    std::filesystem::create_directories(directory);

    std::string storedId = readWholeFile(idPath);
    while (!storedId.empty() &&
           (storedId.back() == '\n' || storedId.back() == '\r' || storedId.back() == ' '))
        storedId.pop_back();
    if (storedId.empty() || storedId.size() > 128) {
        storedId = "deunic-" + randomHex(16);
        writeWholeFile(idPath, storedId + "\n");
    }
    identity.deviceId = storedId;

    const bool haveBoth = std::filesystem::exists(identity.keyPath) &&
                          std::filesystem::exists(identity.certPath);
    if (haveBoth) {
        FILE* file = std::fopen(identity.certPath.string().c_str(), "rb");
        if (file) {
            X509* cert = PEM_read_X509(file, nullptr, nullptr, nullptr);
            std::fclose(file);
            if (cert) {
                identity.fingerprint = fingerprintOfCert(cert);
                X509_free(cert);
            }
        }
    }
    if (!haveBoth || identity.fingerprint.empty()) {
        EVP_PKEY_CTX* keyCtx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
        EVP_PKEY* key = nullptr;
        if (!keyCtx ||
            EVP_PKEY_keygen_init(keyCtx) <= 0 ||
            EVP_PKEY_CTX_set_ec_paramgen_curve_nid(keyCtx, NID_X9_62_prime256v1) <= 0 ||
            EVP_PKEY_keygen(keyCtx, &key) <= 0 || !key) {
            if (keyCtx) EVP_PKEY_CTX_free(keyCtx);
            if (key) EVP_PKEY_free(key);
            throw std::runtime_error("Unable to generate device key");
        }
        EVP_PKEY_CTX_free(keyCtx);

        X509* cert = X509_new();
        if (!cert) {
            EVP_PKEY_free(key);
            throw std::runtime_error("Unable to create device certificate");
        }
        X509_set_version(cert, 2);
        ASN1_INTEGER_set(X509_get_serialNumber(cert),
                         static_cast<long>(nowMs() & 0x7fffffffULL) + 1);
        X509_gmtime_adj(X509_get_notBefore(cert), -3600);
        X509_gmtime_adj(X509_get_notAfter(cert), 10L * 365L * 24L * 3600L);
        X509_set_pubkey(cert, key);
        X509_NAME* subject = X509_get_subject_name(cert);
        const std::string cn = "DeUnic:" + identity.deviceId;
        X509_NAME_add_entry_by_txt(subject, "CN", MBSTRING_ASC,
                                   reinterpret_cast<const unsigned char*>(cn.c_str()), -1, -1, 0);
        X509_set_issuer_name(cert, subject);
        if (X509_sign(cert, key, EVP_sha256()) <= 0) {
            X509_free(cert);
            EVP_PKEY_free(key);
            throw std::runtime_error("Unable to sign device certificate");
        }
        identity.fingerprint = fingerprintOfCert(cert);

        FILE* keyFile = std::fopen(identity.keyPath.string().c_str(), "wb");
        if (!keyFile) {
            X509_free(cert);
            EVP_PKEY_free(key);
            throw std::runtime_error("Unable to store device key");
        }
        PEM_write_PrivateKey(keyFile, key, nullptr, nullptr, 0, nullptr, nullptr);
        std::fclose(keyFile);
        FILE* certFile = std::fopen(identity.certPath.string().c_str(), "wb");
        if (!certFile) {
            X509_free(cert);
            EVP_PKEY_free(key);
            throw std::runtime_error("Unable to store device certificate");
        }
        PEM_write_X509(certFile, cert);
        std::fclose(certFile);
        X509_free(cert);
        EVP_PKEY_free(key);
#if !defined(_WIN32)
        ::chmod(identity.keyPath.c_str(), 0600);
        ::chmod(identity.certPath.c_str(), 0644);
#endif
    }
    return identity;
}

// ---------------- PairingStore ----------------

PairingStore::PairingStore(std::filesystem::path path) : path_(std::move(path)) {}

void PairingStore::loadLocked() const {
    if (loaded_) return;
    loaded_ = true;
    const std::string content = readWholeFile(path_);
    std::istringstream input(content);
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        std::vector<std::string> fields;
        std::string field;
        std::istringstream lineStream(line);
        while (std::getline(lineStream, field, '\t')) fields.push_back(field);
        if (fields.size() >= 2 && !fields[0].empty() && !fields[1].empty()) {
            TrustedDevice device;
            device.id = fields[0];
            device.fingerprint = fields[1];
            device.name = fields.size() >= 3 ? fields[2] : fields[0];
            devices_.push_back(std::move(device));
        }
    }
}

void PairingStore::saveLocked() const {
    std::filesystem::create_directories(path_.parent_path());
    std::ofstream output(path_, std::ios::binary | std::ios::trunc);
    for (const auto& device : devices_)
        output << device.id << '\t' << device.fingerprint << '\t' << device.name << '\n';
#if !defined(_WIN32)
    ::chmod(path_.c_str(), 0600);
#endif
}

bool PairingStore::isTrustedFingerprint(std::string_view fingerprint) const {
    if (fingerprint.empty()) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    loadLocked();
    return std::any_of(devices_.begin(), devices_.end(), [&](const TrustedDevice& device) {
        return device.fingerprint == fingerprint;
    });
}

bool PairingStore::isTrustedDevice(std::string_view deviceId, std::string_view fingerprint) const {
    std::lock_guard<std::mutex> lock(mutex_);
    loadLocked();
    return std::any_of(devices_.begin(), devices_.end(), [&](const TrustedDevice& device) {
        return device.id == deviceId && device.fingerprint == fingerprint;
    });
}

bool PairingStore::isPaired(std::string_view deviceId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    loadLocked();
    return std::any_of(devices_.begin(), devices_.end(), [&](const TrustedDevice& device) {
        return device.id == deviceId;
    });
}

void PairingStore::trust(const std::string& deviceId, const std::string& fingerprint,
                         const std::string& name) {
    if (deviceId.empty() || fingerprint.empty()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    loadLocked();
    devices_.erase(std::remove_if(devices_.begin(), devices_.end(),
                                    [&](const TrustedDevice& d) { return d.id == deviceId; }),
                   devices_.end());
    TrustedDevice device;
    device.id = sanitizeDiscoveryField(deviceId);
    device.fingerprint = fingerprint;
    device.name = sanitizeDiscoveryField(name.empty() ? deviceId : name);
    devices_.push_back(std::move(device));
    saveLocked();
}

void PairingStore::untrust(std::string_view deviceId) {
    std::lock_guard<std::mutex> lock(mutex_);
    loadLocked();
    devices_.erase(std::remove_if(devices_.begin(), devices_.end(),
                                    [&](const TrustedDevice& d) { return d.id == deviceId; }),
                   devices_.end());
    saveLocked();
}

std::vector<TrustedDevice> PairingStore::list() const {
    std::lock_guard<std::mutex> lock(mutex_);
    loadLocked();
    return devices_;
}

std::optional<TrustedDevice> PairingStore::find(std::string_view deviceId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    loadLocked();
    for (const auto& device : devices_)
        if (device.id == deviceId) return device;
    return std::nullopt;
}

// ---------------- JSON event helpers (public) ----------------

std::string transferProgressJson(const TransferProgress& progress) {
    return jsonSerialize(progressToJson(progress));
}

std::string incomingOfferJson(const IncomingOfferInfo& offer) {
    return jsonSerialize(offerToJson(offer));
}

std::string transferEventJson(const TransferEvent& event) {
    JsonValue root = JsonValue::makeObject();
    switch (event.kind) {
        case TransferEventKind::Progress:
            root.object["kind"] = JsonValue::makeString("progress");
            root.object["progress"] = progressToJson(event.progress);
            break;
        case TransferEventKind::IncomingOffer:
            root.object["kind"] = JsonValue::makeString("incoming_offer");
            root.object["offer"] = offerToJson(event.offer);
            if (!event.progress.transferId.empty())
                root.object["progress"] = progressToJson(event.progress);
            break;
        case TransferEventKind::IncomingResolved:
            root.object["kind"] = JsonValue::makeString("incoming_resolved");
            root.object["offer"] = offerToJson(event.offer);
            root.object["progress"] = progressToJson(event.progress);
            break;
        case TransferEventKind::PairingRequest:
            root.object["kind"] = JsonValue::makeString("pairing_request");
            root.object["pairing"] = pairingToJson(event.pairing);
            break;
        case TransferEventKind::PairingResolved:
            root.object["kind"] = JsonValue::makeString("pairing_resolved");
            root.object["pairing"] = pairingToJson(event.pairing);
            break;
        case TransferEventKind::Paired:
            root.object["kind"] = JsonValue::makeString("paired");
            root.object["peerId"] = JsonValue::makeString(event.peerId);
            root.object["peerName"] = JsonValue::makeString(event.peerName);
            root.object["fingerprint"] = JsonValue::makeString(event.fingerprint);
            break;
        case TransferEventKind::Unpaired:
            root.object["kind"] = JsonValue::makeString("unpaired");
            root.object["peerId"] = JsonValue::makeString(event.peerId);
            root.object["peerName"] = JsonValue::makeString(event.peerName);
            break;
        case TransferEventKind::DevicesChanged:
            root.object["kind"] = JsonValue::makeString("devices_changed");
            break;
    }
    return jsonSerialize(root);
}

// ---------------- TransferManager ----------------

struct TransferManager::Session {
    TransferProgress progress;
    std::vector<TransferSourceItem> sources;
    std::atomic<bool> cancelled{false};
    std::atomic<std::uint64_t> doneBytes{0};
    std::atomic<Sock> socket{-1};
    std::mutex mutex;
    std::uint64_t lastEmitMs = 0;
    std::uint64_t lastEmitBytes = 0;
    double smoothedBps = 0.0;
    // Steady-clock time the session first reached a terminal status
    // (0 while active). Guards the finished-history cap in
    // pruneFinishedSessionsLocked(). Written under mutex.
    std::uint64_t finishedAtMs = 0;
};

bool isTerminalStatus(TransferStatus status) {
    return status == TransferStatus::Completed || status == TransferStatus::Failed ||
           status == TransferStatus::Cancelled;
}

namespace {

bool probeWritableDir(const std::filesystem::path& dir, std::string& error) {
    std::error_code ec;
    if (dir.empty()) {
        error = "Choose a folder.";
        return false;
    }
    if (std::filesystem::exists(dir, ec)) {
        if (!std::filesystem::is_directory(dir, ec)) {
            error = "That path is not a folder.";
            return false;
        }
    } else {
        std::filesystem::create_directories(dir, ec);
        if (ec) {
            error = "Could not create the folder: " + dir.generic_string();
            return false;
        }
    }
    const auto probe = dir / ".deunic-write-test";
    {
        std::ofstream out(probe, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "Folder is not writable: " + dir.generic_string();
            return false;
        }
        out << "ok";
        out.flush();
        if (!out) {
            std::filesystem::remove(probe, ec);
            error = "Folder is not writable: " + dir.generic_string();
            return false;
        }
    }
    std::filesystem::remove(probe, ec);
    return true;
}

std::string readTrimmedLine(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in) return {};
    std::string line;
    if (!std::getline(in, line)) return {};
    const auto begin = line.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return {};
    const auto end = line.find_last_not_of(" \t\r\n");
    return line.substr(begin, end - begin + 1);
}

}  // namespace

std::filesystem::path TransferManager::receiveDir() const {
    std::lock_guard<std::mutex> lock(receiveDirMutex_);
    return config_.receiveDir;
}

bool TransferManager::setReceiveDir(const std::filesystem::path& dir, std::string& error) {
    error.clear();
    std::error_code ec;
    const auto canonical =
        std::filesystem::weakly_canonical(std::filesystem::absolute(dir, ec), ec);
    if (!probeWritableDir(canonical, error)) return false;

    std::lock_guard<std::mutex> lock(receiveDirMutex_);
    const auto previous = config_.receiveDir;
    config_.receiveDir = canonical;

    const auto settingsFile = config_.dataDir / "sharing" / "receive_dir.txt";
    std::filesystem::create_directories(settingsFile.parent_path(), ec);
    const auto tmpFile = std::filesystem::path(settingsFile.string() + ".tmp");
    bool written = false;
    {
        std::ofstream out(tmpFile, std::ios::binary | std::ios::trunc);
        if (out) {
            out << canonical.generic_string() << "\n";
            out.flush();
            written = static_cast<bool>(out);
        }
    }
    if (written) {
        std::filesystem::rename(tmpFile, settingsFile, ec);
        if (ec) {
            ec.clear();
            std::filesystem::remove(settingsFile, ec);
            ec.clear();
            std::filesystem::rename(tmpFile, settingsFile, ec);
        }
    }
    if (!written || ec) {
        std::filesystem::remove(tmpFile, ec);
        config_.receiveDir = previous;
        error = "Could not save the download location.";
        return false;
    }
    return true;
}

TransferManager::TransferManager(Config config)
    : config_(std::move(config)),
      identity_(DeviceIdentity::loadOrCreate(config_.dataDir / "sharing")),
      pairing_(config_.dataDir / "sharing" / "trusted_devices.txt"),
      slots_(config_.maxConcurrent > 0 ? config_.maxConcurrent : 4) {
    std::filesystem::create_directories(config_.receiveDir);
    std::filesystem::create_directories(config_.dataDir);
}

TransferManager::~TransferManager() { stop(); }

bool TransferManager::start(EventCallback callback) {
    {
        std::lock_guard<std::mutex> lock(callbackMutex_);
        callback_ = std::move(callback);
    }
    {
        const auto saved =
            readTrimmedLine(config_.dataDir / "sharing" / "receive_dir.txt");
        if (!saved.empty()) {
            std::string error;
            const auto savedPath = std::filesystem::weakly_canonical(saved);
            if (probeWritableDir(savedPath, error)) {
                std::lock_guard<std::mutex> lock(receiveDirMutex_);
                config_.receiveDir = savedPath;
            }
        }
    }
    if (running_) return true;
#if !defined(_WIN32)
    std::signal(SIGPIPE, SIG_IGN);
#endif
#if defined(_WIN32)
    static struct WsaInit {
        WsaInit() { WSADATA data{}; WSAStartup(MAKEWORD(2, 2), &data); }
        ~WsaInit() { WSACleanup(); }
    } wsaInit;
    (void)wsaInit;
#endif
    Sock listen = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#if defined(_WIN32)
    if (listen == static_cast<Sock>(INVALID_SOCKET)) return false;
#else
    if (listen < 0) return false;
#endif
    int reuse = 1;
#if defined(_WIN32)
    ::setsockopt(static_cast<SOCKET>(listen), SOL_SOCKET, SO_REUSEADDR,
                 reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
    ::setsockopt(static_cast<int>(listen), SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(config_.listenPort);
#if defined(_WIN32)
    if (::bind(static_cast<SOCKET>(listen), reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
        ::listen(static_cast<SOCKET>(listen), 16) == SOCKET_ERROR) {
#else
    if (::bind(static_cast<int>(listen), reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 ||
        ::listen(static_cast<int>(listen), 16) < 0) {
#endif
        closeSock(listen);
        return false;
    }
    listenSocket_ = listen;
    running_ = true;
    serverThread_ = std::thread([this] { serverLoop(); });
    return true;
}

void TransferManager::stop() {
    const bool wasRunning = running_.exchange(false);
    receivePathsCondition_.notify_all();
    if (wasRunning || listenSocket_ != kInvalidSocket) {
        closeSock(listenSocket_);
        listenSocket_ = kInvalidSocket;
    }
    {
        std::lock_guard<std::mutex> lock(incomingMutex_);
        for (auto& [id, decision] : incomingDecisions_) {
            std::lock_guard<std::mutex> dlock(decision->mutex);
            decision->decided = true;
            decision->accepted = false;
        }
        for (auto& d : incomingDecisions_) d.second->condition.notify_all();
    }
    {
        std::lock_guard<std::mutex> lock(pairingMutex_);
        auto wake = [](std::unordered_map<std::string, std::shared_ptr<PendingDecision>>& map) {
            for (auto& [id, decision] : map) {
                {
                    std::lock_guard<std::mutex> dlock(decision->mutex);
                    decision->decided = true;
                    decision->accepted = false;
                }
                decision->condition.notify_all();
            }
        };
        wake(pairingDecisions_);
        wake(pairingOutDecisions_);
    }
    {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        for (auto& [id, session] : sessions_) {
            session->cancelled = true;
            const Sock s = session->socket.load();
            if (s != kInvalidSocket) shutdownSock(s);
        }
    }
    if (serverThread_.joinable()) serverThread_.join();
    std::vector<WorkerThread> workers;
    {
        std::lock_guard<std::mutex> lock(workersMutex_);
        workers.swap(workers_);
    }
    for (auto& worker : workers)
        if (worker.thread.joinable()) worker.thread.join();
}

void TransferManager::setDeviceResolver(DeviceResolver resolver) {
    std::lock_guard<std::mutex> lock(resolverMutex_);
    resolver_ = std::move(resolver);
}

std::optional<SharingDevice> TransferManager::resolvePeer(const std::string& peerId) {
    std::lock_guard<std::mutex> lock(resolverMutex_);
    if (resolver_) return resolver_(peerId);
    return std::nullopt;
}

void TransferManager::emit(const TransferEvent& event) {
    EventCallback callback;
    {
        std::lock_guard<std::mutex> lock(callbackMutex_);
        callback = callback_;
    }
    if (callback) callback(event);
}

bool TransferManager::spawnWorker(std::function<void()> worker) {
    std::lock_guard<std::mutex> lock(workersMutex_);
    if (!running_) return false;
    for (auto it = workers_.begin(); it != workers_.end();) {
        if (it->completed->load()) {
            if (it->thread.joinable()) it->thread.join();
            it = workers_.erase(it);
        } else {
            ++it;
        }
    }
    auto completed = std::make_shared<std::atomic<bool>>(false);
    workers_.push_back({
        std::thread([worker = std::move(worker), completed] {
            worker();
            completed->store(true);
        }),
        std::move(completed)
    });
    return true;
}

std::string TransferManager::newId(const char* prefix) {
    return std::string(prefix) + "-" + randomHex(12);
}

void TransferManager::emitProgress(const std::shared_ptr<Session>& session) {
    TransferProgress snapshot;
    {
        std::lock_guard<std::mutex> lock(session->mutex);
        snapshot = session->progress;
        if (isTerminalStatus(snapshot.status) && session->finishedAtMs == 0)
            session->finishedAtMs = nowMs();
    }
    snapshot.transferredBytes = session->doneBytes.load();
    TransferEvent event;
    event.kind = TransferEventKind::Progress;
    event.progress = snapshot;
    emit(event);
}

bool TransferManager::waitDecision(const std::shared_ptr<PendingDecision>& decision,
                                   int timeoutMs, const std::atomic<bool>* running) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    std::unique_lock<std::mutex> lock(decision->mutex);
    while (!decision->decided) {
        if (running && !running->load()) return false;
        if (decision->condition.wait_until(lock, deadline) == std::cv_status::timeout)
            return false;
        if (decision->decided) break;
        if (std::chrono::steady_clock::now() >= deadline) return false;
    }
    return decision->accepted;
}

void TransferManager::serverLoop() {
    while (running_) {
        fd_set readSet{};
        FD_ZERO(&readSet);
#if defined(_WIN32)
        FD_SET(static_cast<SOCKET>(listenSocket_), &readSet);
#else
        FD_SET(static_cast<int>(listenSocket_), &readSet);
#endif
        timeval timeout{};
        timeout.tv_sec = 0;
        timeout.tv_usec = 250000;
#if defined(_WIN32)
        if (::select(0, &readSet, nullptr, nullptr, &timeout) <= 0) continue;
#else
        if (::select(static_cast<int>(listenSocket_) + 1, &readSet, nullptr, nullptr, &timeout) <= 0)
            continue;
#endif
        sockaddr_in source{};
#if defined(_WIN32)
        int sourceSize = sizeof(source);
        SOCKET raw = ::accept(static_cast<SOCKET>(listenSocket_),
                              reinterpret_cast<sockaddr*>(&source), &sourceSize);
        if (raw == INVALID_SOCKET) {
            if (running_) continue;
            break;
        }
        const Sock accepted = static_cast<Sock>(raw);
#else
        socklen_t sourceSize = sizeof(source);
        const int raw = ::accept(static_cast<int>(listenSocket_),
                                 reinterpret_cast<sockaddr*>(&source), &sourceSize);
        if (raw < 0) {
            if (running_) continue;
            break;
        }
        const Sock accepted = raw;
#endif
        if (!connectionSlots_.try_acquire_for(std::chrono::milliseconds(200))) {
            closeSock(accepted);
            continue;
        }
        setSockTimeout(accepted, 5000);
        if (!spawnWorker([this, accepted] {
                handleConnection(accepted);
                connectionSlots_.release();
            })) {
            connectionSlots_.release();
            closeSock(accepted);
        }
    }
}

std::vector<PairingRequestInfo> TransferManager::pendingPairingRequests() const {
    std::lock_guard<std::mutex> lock(pairingMutex_);
    std::vector<PairingRequestInfo> result;
    for (const auto& [id, info] : pairingRequests_) result.push_back(info);
    return result;
}

void TransferManager::respondPairing(const std::string& incomingId, bool accept) {
    std::shared_ptr<PendingDecision> decision;
    {
        std::lock_guard<std::mutex> lock(pairingMutex_);
        auto found = pairingDecisions_.find(incomingId);
        if (found != pairingDecisions_.end()) decision = found->second;
        if (!decision) {
            auto out = pairingOutDecisions_.find(incomingId);
            if (out != pairingOutDecisions_.end()) decision = out->second;
        }
    }
    if (!decision) return;
    {
        std::lock_guard<std::mutex> lock(decision->mutex);
        decision->decided = true;
        decision->accepted = accept;
    }
    decision->condition.notify_all();
}

bool TransferManager::unpair(const std::string& deviceId) {
    if (!pairing_.isPaired(deviceId)) return false;
    pairing_.untrust(deviceId);
    TransferEvent event;
    event.kind = TransferEventKind::Unpaired;
    event.peerId = deviceId;
    emit(event);
    return true;
}

std::vector<IncomingOfferInfo> TransferManager::pendingIncoming() const {
    std::lock_guard<std::mutex> lock(incomingMutex_);
    std::vector<IncomingOfferInfo> result;
    for (const auto& [id, offer] : incomingOffers_) result.push_back(offer);
    return result;
}

void TransferManager::respondIncoming(const std::string& incomingId, bool accept) {
    std::shared_ptr<PendingDecision> decision;
    {
        std::lock_guard<std::mutex> lock(incomingMutex_);
        auto found = incomingDecisions_.find(incomingId);
        if (found != incomingDecisions_.end()) decision = found->second;
    }
    if (!decision) return;
    {
        std::lock_guard<std::mutex> lock(decision->mutex);
        decision->decided = true;
        decision->accepted = accept;
    }
    decision->condition.notify_all();
}

std::vector<TransferProgress> TransferManager::transfers() const {
    std::lock_guard<std::mutex> lock(sessionsMutex_);
    std::vector<TransferProgress> result;
    for (const auto& [id, session] : sessions_) {
        std::lock_guard<std::mutex> slock(session->mutex);
        TransferProgress snapshot = session->progress;
        if (isTerminalStatus(snapshot.status) && session->finishedAtMs == 0)
            session->finishedAtMs = nowMs();
        snapshot.transferredBytes = session->doneBytes.load();
        result.push_back(std::move(snapshot));
    }
    return result;
}

void TransferManager::pruneFinishedSessionsLocked(std::size_t keepFinished) {
    std::vector<std::pair<std::uint64_t, std::string>> finished;
    for (const auto& [id, session] : sessions_) {
        std::lock_guard<std::mutex> slock(session->mutex);
        if (isTerminalStatus(session->progress.status))
            finished.emplace_back(session->finishedAtMs, id);
    }
    if (finished.size() <= keepFinished) return;
    std::sort(finished.begin(), finished.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });
    for (std::size_t i = keepFinished; i < finished.size(); ++i)
        sessions_.erase(finished[i].second);
}

bool TransferManager::dismissTransfer(const std::string& transferId) {
    std::lock_guard<std::mutex> lock(sessionsMutex_);
    auto found = sessions_.find(transferId);
    if (found == sessions_.end()) return false;
    {
        std::lock_guard<std::mutex> slock(found->second->mutex);
        if (!isTerminalStatus(found->second->progress.status)) return false;
    }
    sessions_.erase(found);
    return true;
}

std::size_t TransferManager::clearFinishedTransfers() {
    std::lock_guard<std::mutex> lock(sessionsMutex_);
    std::size_t removed = 0;
    for (auto it = sessions_.begin(); it != sessions_.end();) {
        bool terminal = false;
        {
            std::lock_guard<std::mutex> slock(it->second->mutex);
            terminal = isTerminalStatus(it->second->progress.status);
        }
        if (terminal) {
            it = sessions_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

bool TransferManager::cancelTransfer(const std::string& transferId) {
    std::shared_ptr<Session> session;
    {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        auto found = sessions_.find(transferId);
        if (found == sessions_.end()) return false;
        session = found->second;
    }
    session->cancelled = true;
    const Sock s = session->socket.load();
    if (s != kInvalidSocket) shutdownSock(s);
    return true;
}

bool TransferManager::retryTransfer(const std::string& transferId) {
    if (!running_) return false;
    std::shared_ptr<Session> session;
    {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        auto found = sessions_.find(transferId);
        if (found == sessions_.end()) return false;
        session = found->second;
    }
    {
        std::lock_guard<std::mutex> lock(session->mutex);
        if (session->progress.outgoing == false) return false;
        // Only a failed or cancelled outgoing transfer may be retried.
        // Retrying a completed one would silently re-send the files.
        if (session->progress.status != TransferStatus::Failed &&
            session->progress.status != TransferStatus::Cancelled)
            return false;
        session->progress.status = TransferStatus::Pending;
        session->progress.error.clear();
        session->progress.bytesPerSecond = 0;
        session->progress.etaSeconds = -1;
        session->lastEmitMs = 0;
        session->lastEmitBytes = 0;
        session->smoothedBps = 0;
        session->finishedAtMs = 0;
    }
    session->cancelled = false;
    session->doneBytes = 0;
    if (!spawnWorker([this, session] { runOutgoingSession(session); })) {
        std::lock_guard<std::mutex> lock(session->mutex);
        session->progress.status = TransferStatus::Failed;
        session->progress.error = "Transfer service is stopped.";
        return false;
    }
    return true;
}

std::string TransferManager::sendTo(const std::string& peerId,
                                   const std::vector<std::filesystem::path>& sources) {
    if (!running_ || sources.empty()) return {};
    auto session = std::make_shared<Session>();
    session->sources = buildTransferSources(sources);
    if (session->sources.empty()) return {};
    const std::string groupId = newId("grp");
    const std::string transferId = newId("tx");
    session->progress.transferId = transferId;
    session->progress.groupId = groupId;
    session->progress.peerId = peerId;
    session->progress.peerName = peerId;
    session->progress.outgoing = true;
    session->progress.status = TransferStatus::Pending;
    std::uint64_t total = 0;
    for (const auto& source : session->sources)
        if (!source.item.directory) total += source.item.size;
    session->progress.totalBytes = total;
    {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        sessions_[transferId] = session;
        pruneFinishedSessionsLocked();
    }
    emitProgress(session);
    if (!spawnWorker([this, session] { runOutgoingSession(session); })) {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        sessions_.erase(transferId);
        return {};
    }
    return transferId;
}

bool TransferManager::requestPairing(const std::string& peerId) {
    if (!running_) return false;
    auto peer = resolvePeer(peerId);
    if (!peer) return false;
    const unsigned char codeBytes[4] = {0, 0, 0, 0};
    std::vector<unsigned char> raw(4);
    if (RAND_bytes(raw.data(), 4) != 1) raw = {codeBytes[0], codeBytes[1], codeBytes[2], codeBytes[3]};
    const std::uint32_t numeric = (static_cast<std::uint32_t>(raw[0]) << 24) |
                                  (static_cast<std::uint32_t>(raw[1]) << 16) |
                                  (static_cast<std::uint32_t>(raw[2]) << 8) |
                                  static_cast<std::uint32_t>(raw[3]);
    std::ostringstream codeStream;
    codeStream << std::setw(6) << std::setfill('0') << (numeric % 1000000);
    const std::string code = codeStream.str();
    return spawnWorker([this, peer = *peer, code] {
        std::string peerName;
        const bool accepted = runPairingClient(peer, code, peerName);
        PairingRequestInfo info;
        info.peerId = peer.id;
        info.peerName = peerName.empty() ? peer.name : peerName;
        info.fingerprint = peer.fingerprint;
        info.code = code;
        info.outgoing = true;
        if (accepted) {
            TransferEvent paired;
            paired.kind = TransferEventKind::Paired;
            paired.peerId = peer.id;
            paired.peerName = info.peerName;
            paired.fingerprint = info.fingerprint;
            emit(paired);
        }
        TransferEvent resolved;
        resolved.kind = TransferEventKind::PairingResolved;
        resolved.pairing = info;
        emit(resolved);
    });
}

bool TransferManager::runPairingClient(const SharingDevice& peer, const std::string& code,
                                       std::string& peerNameOut) {
    Sock sock = connectTcp(peer.address, peer.transferPort, 10000);
    if (sock == kInvalidSocket) return false;
    auto tls = makeClientTls(identity_, pairing_, true);
    if (!tls) {
        closeSock(sock);
        return false;
    }
    SSL_set_fd(tls->ssl, static_cast<int>(sock));
    if (SSL_connect(tls->ssl) != 1) {
        closeSock(sock);
        return false;
    }
    const std::atomic<bool> never{false};
    JsonValue hello = makeHello(identity_.deviceId, config_.deviceName, config_.platform,
                                "pair", config_.listenPort, identity_.fingerprint);
    if (!sendControl(tls->ssl, hello, &never)) {
        closeSock(sock);
        return false;
    }
    JsonValue request = JsonValue::makeObject();
    request.object["type"] = JsonValue::makeString("pair_request");
    request.object["code"] = JsonValue::makeString(code);
    request.object["deviceId"] = JsonValue::makeString(identity_.deviceId);
    request.object["name"] = JsonValue::makeString(config_.deviceName);
    if (!sendControl(tls->ssl, request, &never)) {
        closeSock(sock);
        return false;
    }
    PairingRequestInfo outgoing;
    outgoing.peerId = peer.id;
    outgoing.peerName = peer.name;
    outgoing.fingerprint = peerFingerprint(*tls);
    outgoing.code = code;
    outgoing.outgoing = true;
    TransferEvent event;
    event.kind = TransferEventKind::PairingRequest;
    event.pairing = outgoing;
    emit(event);

    ReceivedFrame frame;
    unsigned char header[4];
    bool readOk = sslReadAll(tls->ssl, header, sizeof(header), &never);
    unsigned char frameType = 0;
    if (readOk) {
        readOk = sslReadAll(tls->ssl, &frameType, 1, &never);
    }
    std::uint32_t total = 0;
    if (readOk) {
        total = (static_cast<std::uint32_t>(header[0]) << 24) |
                (static_cast<std::uint32_t>(header[1]) << 16) |
                (static_cast<std::uint32_t>(header[2]) << 8) |
                static_cast<std::uint32_t>(header[3]);
        if (total == 0 || total > kMaxFramePayload) readOk = false;
    }
    std::string payload;
    if (readOk) {
        payload.assign(total - 1, '\0');
        readOk = sslReadAll(tls->ssl, payload.data(), payload.size(), &never);
    }
    const std::string captured = peerFingerprint(*tls);
    closeSock(sock);
    if (!readOk || frameType != kFrameControl) return false;
    auto parsed = parseJson(payload);
    if (!parsed) return false;
    const std::string type = strField(*parsed, "type");
    if (type != "pair_accept") return false;
    peerNameOut = strField(*parsed, "name", peer.name);
    const std::string peerId = strField(*parsed, "deviceId", peer.id);
    pairing_.trust(peerId, captured, peerNameOut);
    return true;
}

namespace {

bool readFrameTyped(SSL* ssl, ReceivedFrame& out, const std::atomic<bool>* cancelled) {
    unsigned char header[4];
    if (!sslReadAll(ssl, header, sizeof(header), cancelled)) return false;
    std::uint32_t total = (static_cast<std::uint32_t>(header[0]) << 24) |
                          (static_cast<std::uint32_t>(header[1]) << 16) |
                          (static_cast<std::uint32_t>(header[2]) << 8) |
                          static_cast<std::uint32_t>(header[3]);
    if (total == 0 || total > kMaxFramePayload) return false;
    unsigned char type = 0;
    if (!sslReadAll(ssl, &type, 1, cancelled)) return false;
    out.type = type;
    out.payload.assign(total - 1, '\0');
    if (!out.payload.empty() &&
        !sslReadAll(ssl, out.payload.data(), out.payload.size(), cancelled))
        return false;
    return true;
}

} // namespace

void TransferManager::runOutgoingSession(std::shared_ptr<Session> session) {
    auto setStatus = [&](TransferStatus status, const std::string& error = {}) {
        {
            std::lock_guard<std::mutex> lock(session->mutex);
            session->progress.status = status;
            if (!error.empty()) session->progress.error = error;
            if (status == TransferStatus::Completed || status == TransferStatus::Failed ||
                status == TransferStatus::Cancelled) {
                session->progress.bytesPerSecond = 0;
                session->progress.etaSeconds = -1;
            }
        }
        emitProgress(session);
    };

    auto peer = resolvePeer(session->progress.peerId);
    if (!peer) {
        setStatus(TransferStatus::Failed, "Device not found or offline.");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(session->mutex);
        if (session->progress.peerName == session->progress.peerId)
            session->progress.peerName = peer->name;
    }
    // No pre-pairing gate: any nearby device may offer a transfer, and the
    // receiver's Accept is the trust decision (it records the peer's TLS
    // fingerprint). Pairing remains available as an explicit alternative.
    const bool wasPaired = pairing_.isPaired(peer->id);

    setStatus(TransferStatus::Preparing);
    Sock sock = connectTcp(peer->address, peer->transferPort, 10000);
    if (sock == kInvalidSocket) {
        setStatus(TransferStatus::Failed, "Could not connect to device.");
        return;
    }
    session->socket = sock;
    auto tls = makeClientTls(identity_, pairing_, true);
    if (!tls) {
        closeSock(sock);
        session->socket = kInvalidSocket;
        setStatus(TransferStatus::Failed, "TLS setup failed.");
        return;
    }
    SSL_set_fd(tls->ssl, static_cast<int>(sock));
    if (SSL_connect(tls->ssl) != 1) {
        closeSock(sock);
        session->socket = kInvalidSocket;
        setStatus(TransferStatus::Failed, "Secure connection failed. Device may not be paired.");
        return;
    }

    auto failWith = [&](const std::string& message) {
        closeSock(sock);
        session->socket = kInvalidSocket;
        if (session->cancelled.load())
            setStatus(TransferStatus::Cancelled, message.empty() ? "Cancelled." : message);
        else
            setStatus(TransferStatus::Failed, message);
    };

    JsonValue hello = makeHello(identity_.deviceId, config_.deviceName, config_.platform,
                                "transfer", config_.listenPort, identity_.fingerprint);
    if (!sendControl(tls->ssl, hello, &session->cancelled)) {
        failWith("Connection lost.");
        return;
    }
    ReceivedFrame helloFrame;
    if (!readFrameTyped(tls->ssl, helloFrame, &session->cancelled) ||
        helloFrame.type != kFrameControl) {
        failWith(session->cancelled.load() ? "Cancelled." : "Secure handshake failed.");
        return;
    }
    auto helloParsed = parseJson(helloFrame.payload);
    if (!helloParsed || strField(*helloParsed, "type") != "hello_ack") {
        std::string error = helloParsed ? strField(*helloParsed, "message") : "";
        failWith(error.empty() ? "Receiver did not accept the secure handshake." : error);
        return;
    }

    setStatus(TransferStatus::WaitingForApproval);
    JsonValue offer = JsonValue::makeObject();
    offer.object["type"] = JsonValue::makeString("transfer_offer");
    offer.object["transferId"] = JsonValue::makeString(session->progress.transferId);
    offer.object["senderId"] = JsonValue::makeString(identity_.deviceId);
    offer.object["senderName"] = JsonValue::makeString(config_.deviceName);
    JsonValue items = JsonValue::makeArray();
    for (const auto& source : session->sources) {
        JsonValue entry = JsonValue::makeObject();
        entry.object["relativePath"] = JsonValue::makeString(source.item.relativePath);
        entry.object["size"] = JsonValue::makeNumber(static_cast<double>(source.item.size));
        entry.object["directory"] = JsonValue::makeBool(source.item.directory);
        items.array.push_back(std::move(entry));
    }
    offer.object["items"] = std::move(items);
    if (!sendControl(tls->ssl, offer, &session->cancelled)) {
        failWith("Connection lost while sending the offer.");
        return;
    }
    ReceivedFrame reply;
    if (!readFrameTyped(tls->ssl, reply, &session->cancelled) || reply.type != kFrameControl) {
        failWith(session->cancelled.load() ? "Cancelled." : "No answer from receiver.");
        return;
    }
    auto replyParsed = parseJson(reply.payload);
    const std::string replyType = replyParsed ? strField(*replyParsed, "type") : "";
    if (replyType == "offer_rejected") {
        failWith("Receiver rejected the transfer.");
        {
            std::lock_guard<std::mutex> lock(session->mutex);
            session->progress.status = TransferStatus::Cancelled;
            session->progress.error = "Receiver rejected the transfer.";
        }
        emitProgress(session);
        closeSock(sock);
        session->socket = kInvalidSocket;
        return;
    }
    if (replyType != "offer_accepted") {
        std::string error = replyParsed ? strField(*replyParsed, "message") : "";
        failWith(error.empty() ? "Receiver did not accept the transfer." : error);
        return;
    }
    if (!wasPaired) {
        const std::string captured = peerFingerprint(*tls);
        if (!captured.empty()) {
            pairing_.trust(peer->id, captured, peer->name);
            TransferEvent pairedEvent;
            pairedEvent.kind = TransferEventKind::Paired;
            pairedEvent.peerId = peer->id;
            pairedEvent.peerName = peer->name;
            pairedEvent.fingerprint = captured;
            emit(pairedEvent);
        }
    }

    bool slotAcquired = false;
    while (running_ && !session->cancelled.load()) {
        if (slots_.try_acquire_for(std::chrono::milliseconds(200))) {
            slotAcquired = true;
            break;
        }
    }
    if (!slotAcquired) {
        failWith(session->cancelled.load() ? "Cancelled." : "Shutting down.");
        return;
    }
    struct SlotGuard {
        std::counting_semaphore<>& sem;
        ~SlotGuard() { sem.release(); }
    } slotGuard{slots_};

    setStatus(TransferStatus::Transferring);
    session->doneBytes = 0;
    std::uint64_t lastReportMs = 0;
    std::uint64_t lastReportBytes = 0;

    for (std::size_t index = 0; index < session->sources.size(); ++index) {
        const auto& source = session->sources[index];
        {
            std::lock_guard<std::mutex> lock(session->mutex);
            session->progress.currentItem = source.item.relativePath;
        }
        JsonValue itemHeader = JsonValue::makeObject();
        itemHeader.object["type"] = JsonValue::makeString("item_header");
        itemHeader.object["index"] = JsonValue::makeNumber(static_cast<double>(index));
        itemHeader.object["relativePath"] = JsonValue::makeString(source.item.relativePath);
        itemHeader.object["size"] = JsonValue::makeNumber(static_cast<double>(source.item.size));
        itemHeader.object["directory"] = JsonValue::makeBool(source.item.directory);
        if (!sendControl(tls->ssl, itemHeader, &session->cancelled)) {
            failWith(session->cancelled.load() ? "Cancelled." : "Connection lost.");
            return;
        }
        ReceivedFrame ready;
        if (!readFrameTyped(tls->ssl, ready, &session->cancelled) ||
            ready.type != kFrameControl) {
            failWith(session->cancelled.load() ? "Cancelled." : "Receiver did not answer.");
            return;
        }
        auto readyParsed = parseJson(ready.payload);
        if (!readyParsed || strField(*readyParsed, "type") != "item_ready") {
            failWith("Receiver protocol error.");
            return;
        }
        std::uint64_t offset = uintField(*readyParsed, "offset");
        const std::string prefixHash = strField(*readyParsed, "prefixSha256");

        if (source.item.directory) {
            JsonValue done = JsonValue::makeObject();
            done.object["type"] = JsonValue::makeString("item_done");
            done.object["index"] = JsonValue::makeNumber(static_cast<double>(index));
            done.object["sha256"] = JsonValue::makeString("");
            if (!sendControl(tls->ssl, done, &session->cancelled)) {
                failWith("Connection lost.");
                return;
            }
            ReceivedFrame itemReply;
            if (!readFrameTyped(tls->ssl, itemReply, &session->cancelled) ||
                itemReply.type != kFrameControl) {
                failWith("Connection lost.");
                return;
            }
            auto itemReplyJson = parseJson(itemReply.payload);
            if (!itemReplyJson || strField(*itemReplyJson, "type") != "item_ok") {
                failWith("Receiver protocol error.");
                return;
            }
            continue;
        }

        std::ifstream input(source.source, std::ios::binary);
        if (!input) {
            failWith("Source file became unavailable: " + source.item.relativePath);
            return;
        }
        Sha256 hasher;
        if (offset > 0) {
            if (!hashFileRange(source.source, 0, offset, hasher)) {
                failWith("Could not read source file.");
                return;
            }
            const std::string actualPrefix = [&]() {
                Sha256 copy = hasher;
                return copy.finish();
            }();
            if (!prefixHash.empty() && actualPrefix != prefixHash) {
                JsonValue restart = JsonValue::makeObject();
                restart.object["type"] = JsonValue::makeString("item_restart");
                restart.object["index"] = JsonValue::makeNumber(static_cast<double>(index));
                if (!sendControl(tls->ssl, restart, &session->cancelled)) {
                    failWith("Connection lost.");
                    return;
                }
                ReceivedFrame ready2;
                if (!readFrameTyped(tls->ssl, ready2, &session->cancelled)) {
                    failWith("Connection lost.");
                    return;
                }
                auto ready2Parsed = parseJson(ready2.payload);
                if (!ready2Parsed || strField(*ready2Parsed, "type") != "item_ready") {
                    failWith("Receiver protocol error.");
                    return;
                }
                offset = uintField(*ready2Parsed, "offset");
                hasher.reset();
                if (offset > 0) {
                    offset = 0;
                    hasher.reset();
                }
            }
        }
        if (offset > source.item.size) offset = source.item.size;
        session->doneBytes += offset;
        if (offset > 0) input.seekg(static_cast<std::streamoff>(offset));

        std::uint64_t attemptBytes = offset;
        for (int hashAttempt = 0;; ++hashAttempt) {
        std::uint64_t remaining = source.item.size - (hashAttempt == 0 ? offset : 0);
        std::array<char, kChunkSize> buffer{};
        int zeroStreak = 0;
        while (remaining > 0) {
            if (session->cancelled.load()) {
                failWith("Cancelled.");
                return;
            }
            const auto chunk = static_cast<std::streamsize>(
                std::min<std::uint64_t>(remaining, buffer.size()));
            input.read(buffer.data(), chunk);
            const auto count = input.gcount();
            if (count <= 0) {
                if (++zeroStreak > 3) {
                    failWith("Source file ended early.");
                    return;
                }
                continue;
            }
            zeroStreak = 0;
            hasher.update(buffer.data(), static_cast<std::size_t>(count));
            if (!sendFrame(tls->ssl, kFrameData, buffer.data(),
                           static_cast<std::size_t>(count), &session->cancelled)) {
                failWith(session->cancelled.load() ? "Cancelled." : "Connection lost during transfer.");
                return;
            }
            session->doneBytes += static_cast<std::uint64_t>(count);
            attemptBytes += static_cast<std::uint64_t>(count);
            remaining -= static_cast<std::uint64_t>(count);
            const std::uint64_t now = nowMs();
            if (now - lastReportMs >= 250) {
                double bps = session->smoothedBps;
                if (lastReportMs > 0 && now > lastReportMs) {
                    const double instant = static_cast<double>(session->doneBytes.load() - lastReportBytes) /
                                           (static_cast<double>(now - lastReportMs) / 1000.0);
                    bps = session->smoothedBps <= 0 ? instant
                                                    : session->smoothedBps * 0.7 + instant * 0.3;
                }
                session->smoothedBps = bps;
                {
                    std::lock_guard<std::mutex> lock(session->mutex);
                    session->progress.bytesPerSecond = bps;
                    const std::uint64_t done = session->doneBytes.load();
                    session->progress.etaSeconds = bps > 0 && session->progress.totalBytes > done
                        ? static_cast<double>(session->progress.totalBytes - done) / bps
                        : -1.0;
                }
                lastReportMs = now;
                lastReportBytes = session->doneBytes.load();
                emitProgress(session);
            }
        }

        JsonValue done = JsonValue::makeObject();
        done.object["type"] = JsonValue::makeString("item_done");
        done.object["index"] = JsonValue::makeNumber(static_cast<double>(index));
        done.object["sha256"] = JsonValue::makeString(hasher.finish());
        if (!sendControl(tls->ssl, done, &session->cancelled)) {
            failWith("Connection lost.");
            return;
        }
        ReceivedFrame itemReply;
        if (!readFrameTyped(tls->ssl, itemReply, &session->cancelled) ||
            itemReply.type != kFrameControl) {
            failWith(session->cancelled.load() ? "Cancelled." : "Connection lost.");
            return;
        }
        auto itemParsed = parseJson(itemReply.payload);
        const std::string itemType = itemParsed ? strField(*itemParsed, "type") : "";
        if (itemType == "item_bad") {
            if (hashAttempt >= 2) {
                failWith("Integrity check failed for " + source.item.relativePath);
                return;
            }
            // Receiver truncated its partial file and is ready for a fresh
            // copy of this item; rewind and stream it again.
            ReceivedFrame readyAgain;
            if (!readFrameTyped(tls->ssl, readyAgain, &session->cancelled) ||
                readyAgain.type != kFrameControl) {
                failWith("Connection lost.");
                return;
            }
            auto readyAgainParsed = parseJson(readyAgain.payload);
            if (!readyAgainParsed ||
                strField(*readyAgainParsed, "type") != "item_ready" ||
                uintField(*readyAgainParsed, "offset") != 0) {
                failWith("Receiver protocol error.");
                return;
            }
            session->doneBytes -= attemptBytes;
            attemptBytes = 0;
            hasher.reset();
            input.clear();
            input.seekg(0);
            continue;
        }
        if (itemType != "item_ok") {
            failWith("Receiver protocol error.");
            return;
        }
        break;
        } // hashAttempt loop
    }

    JsonValue end = JsonValue::makeObject();
    end.object["type"] = JsonValue::makeString("transfer_end");
    (void)sendControl(tls->ssl, end, &session->cancelled);
    ReceivedFrame result;
    if (!readFrameTyped(tls->ssl, result, &session->cancelled) || result.type != kFrameControl) {
        failWith(session->cancelled.load() ? "Cancelled." : "No final confirmation from receiver.");
        return;
    }
    auto resultParsed = parseJson(result.payload);
    if (!resultParsed || strField(*resultParsed, "type") != "transfer_result" ||
        !resultParsed->find("success") || !resultParsed->find("success")->asBool()) {
        failWith("Receiver reported a failure.");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(session->mutex);
        session->progress.bytesPerSecond = 0;
        session->progress.etaSeconds = 0;
        session->progress.currentItem.clear();
    }
    setStatus(TransferStatus::Completed);
    closeSock(sock);
    session->socket = kInvalidSocket;
}

void TransferManager::handleConnection(std::intptr_t rawSocket) {
    const Sock sock = toSock(rawSocket);
    const std::atomic<bool> never{false};
    auto pairingTls = makeServerTls(identity_, pairing_, true);
    if (!pairingTls) {
        closeSock(sock);
        return;
    }
    SSL_set_fd(pairingTls->ssl, static_cast<int>(sock));
    if (SSL_accept(pairingTls->ssl) != 1) {
        closeSock(sock);
        return;
    }
    const std::string certFingerprint = peerFingerprint(*pairingTls);

    ReceivedFrame helloFrame;
    if (!readFrameTyped(pairingTls->ssl, helloFrame, &never) ||
        helloFrame.type != kFrameControl) {
        closeSock(sock);
        return;
    }
    auto hello = parseJson(helloFrame.payload);
    if (!hello || strField(*hello, "type") != "hello") {
        closeSock(sock);
        return;
    }
    const std::string purpose = strField(*hello, "purpose", "transfer");
    const std::string peerId = strField(*hello, "deviceId");
    const std::string peerName = strField(*hello, "name", peerId);

    if (purpose == "probe") {
        JsonValue ack = JsonValue::makeObject();
        ack.object["type"] = JsonValue::makeString("hello_ack");
        ack.object["deviceId"] = JsonValue::makeString(identity_.deviceId);
        ack.object["name"] = JsonValue::makeString(config_.deviceName);
        ack.object["platform"] = JsonValue::makeString(config_.platform);
        ack.object["transferPort"] = JsonValue::makeNumber(config_.listenPort);
        ack.object["fingerprint"] = JsonValue::makeString(identity_.fingerprint);
        (void)sendControl(pairingTls->ssl, ack, &never);
        closeSock(sock);
        return;
    }

    if (purpose == "pair") {
        ReceivedFrame requestFrame;
        if (!readFrameTyped(pairingTls->ssl, requestFrame, &never) ||
            requestFrame.type != kFrameControl) {
            closeSock(sock);
            return;
        }
        auto request = parseJson(requestFrame.payload);
        const std::string code = request ? strField(*request, "code") : "";
        const std::string incomingId = newId("inc-pair");
        auto decision = std::make_shared<PendingDecision>();
        PairingRequestInfo info;
        info.incomingId = incomingId;
        info.peerId = peerId;
        info.peerName = peerName;
        info.fingerprint = certFingerprint;
        info.code = code;
        info.outgoing = false;
        {
            std::lock_guard<std::mutex> lock(pairingMutex_);
            pairingRequests_[incomingId] = info;
            pairingDecisions_[incomingId] = decision;
        }
        TransferEvent event;
        event.kind = TransferEventKind::PairingRequest;
        event.pairing = info;
        emit(event);
        const bool accepted = waitDecision(decision, 5 * 60 * 1000, &running_);
        {
            std::lock_guard<std::mutex> lock(pairingMutex_);
            pairingRequests_.erase(incomingId);
            pairingDecisions_.erase(incomingId);
        }
        JsonValue reply = JsonValue::makeObject();
        if (accepted) {
            pairing_.trust(peerId, certFingerprint, peerName);
            reply.object["type"] = JsonValue::makeString("pair_accept");
            reply.object["deviceId"] = JsonValue::makeString(identity_.deviceId);
            reply.object["name"] = JsonValue::makeString(config_.deviceName);
            (void)sendControl(pairingTls->ssl, reply, &never);
            TransferEvent paired;
            paired.kind = TransferEventKind::Paired;
            paired.peerId = peerId;
            paired.peerName = peerName;
            paired.fingerprint = certFingerprint;
            emit(paired);
        } else {
            reply.object["type"] = JsonValue::makeString("pair_reject");
            (void)sendControl(pairingTls->ssl, reply, &never);
        }
        TransferEvent resolved;
        resolved.kind = TransferEventKind::PairingResolved;
        resolved.pairing = info;
        emit(resolved);
        closeSock(sock);
        return;
    }

    if (purpose != "transfer") {
        closeSock(sock);
        return;
    }

    // Unpaired peers may still offer; the user prompt below is the gate.

    JsonValue ack = JsonValue::makeObject();
    ack.object["type"] = JsonValue::makeString("hello_ack");
    ack.object["deviceId"] = JsonValue::makeString(identity_.deviceId);
    ack.object["name"] = JsonValue::makeString(config_.deviceName);
    if (!sendControl(pairingTls->ssl, ack, &never)) {
        closeSock(sock);
        return;
    }

    ReceivedFrame offerFrame;
    if (!readFrameTyped(pairingTls->ssl, offerFrame, &never) ||
        offerFrame.type != kFrameControl) {
        closeSock(sock);
        return;
    }
    auto offerJson = parseJson(offerFrame.payload);
    if (!offerJson || strField(*offerJson, "type") != "transfer_offer") {
        closeSock(sock);
        return;
    }
    const std::string transferId = strField(*offerJson, "transferId");
    IncomingOfferInfo offer;
    offer.transferId = transferId;
    offer.senderId = peerId;
    offer.senderName = strField(*offerJson, "senderName", peerName);
    offer.fingerprint = certFingerprint;
    offer.incomingId = newId("inc");
    bool valid = true;
    if (const JsonValue* items = offerJson->find("items")) {
        if (items->type != JsonValue::Type::Array || items->array.size() > 100000) valid = false;
        for (const auto& item : items->array) {
            TransferItem parsed;
            parsed.relativePath = strField(item, "relativePath");
            parsed.size = uintField(item, "size");
            const JsonValue* directory = item.find("directory");
            parsed.directory = directory ? directory->asBool() : false;
            if (!TransferPathValidator::validateRelativePath(parsed.relativePath)) {
                valid = false;
                break;
            }
            if (!parsed.directory) offer.totalBytes += parsed.size;
            offer.items.push_back(std::move(parsed));
        }
    } else {
        valid = false;
    }
    if (!valid || offer.items.empty()) {
        JsonValue error = JsonValue::makeObject();
        error.object["type"] = JsonValue::makeString("error");
        error.object["message"] = JsonValue::makeString("Invalid transfer offer.");
        (void)sendControl(pairingTls->ssl, error, &never);
        closeSock(sock);
        return;
    }

    auto session = std::make_shared<Session>();
    session->progress.transferId = newId("in");
    session->progress.groupId = transferId;
    session->progress.peerId = peerId;
    session->progress.peerName = offer.senderName;
    session->progress.outgoing = false;
    session->progress.status = TransferStatus::WaitingForApproval;
    session->progress.totalBytes = offer.totalBytes;
    session->socket = sock;
    {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        sessions_[session->progress.transferId] = session;
        pruneFinishedSessionsLocked();
    }

    auto decision = std::make_shared<PendingDecision>();
    {
        std::lock_guard<std::mutex> lock(incomingMutex_);
        incomingOffers_[offer.incomingId] = offer;
        incomingDecisions_[offer.incomingId] = decision;
    }
    {
        TransferEvent event;
        event.kind = TransferEventKind::IncomingOffer;
        event.offer = offer;
        std::lock_guard<std::mutex> slock(session->mutex);
        event.progress = session->progress;
        emit(event);
    }
    emitProgress(session);

    const bool accepted = waitDecision(decision, 5 * 60 * 1000, &running_);
    {
        std::lock_guard<std::mutex> lock(incomingMutex_);
        incomingOffers_.erase(offer.incomingId);
        incomingDecisions_.erase(offer.incomingId);
    }

    auto finishSession = [&](TransferStatus status, const std::string& error) {
        {
            std::lock_guard<std::mutex> lock(session->mutex);
            session->progress.status = status;
            session->progress.error = error;
            // Keep the snapshot counters in sync with the atomic counter so
            // the resolved event reports the real final byte count (100%)
            // instead of the stale 0 from Session creation.
            session->progress.transferredBytes = session->doneBytes.load();
            session->progress.bytesPerSecond = 0;
            session->progress.etaSeconds = status == TransferStatus::Completed ? 0 : -1;
            session->progress.currentItem.clear();
        }
        TransferEvent resolved;
        resolved.kind = TransferEventKind::IncomingResolved;
        resolved.offer = offer;
        {
            std::lock_guard<std::mutex> lock(session->mutex);
            resolved.progress = session->progress;
        }
        emit(resolved);
        emitProgress(session);
    };

    if (!accepted) {
        JsonValue reject = JsonValue::makeObject();
        reject.object["type"] = JsonValue::makeString("offer_rejected");
        (void)sendControl(pairingTls->ssl, reject, &never);
        finishSession(TransferStatus::Cancelled, "Rejected by receiver.");
        closeSock(sock);
        session->socket = kInvalidSocket;
        return;
    }

    if (accepted && !certFingerprint.empty() && !peerId.empty()) {
        // Trust-on-accept: accepting this offer trusts the peer's key for
        // future transfers (the same device is then shown as "Paired").
        pairing_.trust(peerId, certFingerprint, peerName);
    }
    JsonValue acceptMsg = JsonValue::makeObject();
    acceptMsg.object["type"] = JsonValue::makeString("offer_accepted");
    if (!sendControl(pairingTls->ssl, acceptMsg, &session->cancelled)) {
        finishSession(TransferStatus::Cancelled, "Cancelled.");
        closeSock(sock);
        session->socket = kInvalidSocket;
        return;
    }

    bool slotAcquired = false;
    while (running_ && !session->cancelled.load()) {
        if (slots_.try_acquire_for(std::chrono::milliseconds(200))) {
            slotAcquired = true;
            break;
        }
    }
    if (!slotAcquired) {
        finishSession(TransferStatus::Cancelled, "Cancelled.");
        closeSock(sock);
        session->socket = kInvalidSocket;
        return;
    }
    struct SlotGuard {
        std::counting_semaphore<>& sem;
        ~SlotGuard() { sem.release(); }
    } slotGuard{slots_};

    const std::filesystem::path receiveBase = receiveDir();
    std::error_code receiveError;
    std::filesystem::create_directories(receiveBase, receiveError);
    if (receiveError) {
        JsonValue result = JsonValue::makeObject();
        result.object["type"] = JsonValue::makeString("transfer_result");
        result.object["success"] = JsonValue::makeBool(false);
        result.object["message"] = JsonValue::makeString("Could not create the download folder.");
        (void)sendControl(pairingTls->ssl, result, &never);
        finishSession(TransferStatus::Failed, "Could not create the download folder.");
        closeSock(sock);
        session->socket = kInvalidSocket;
        return;
    }
    std::map<std::string, std::string> rootRemap;
    std::vector<std::string> reservedRoots;
    bool reservationStopped = false;
    {
        std::unique_lock<std::mutex> reserveLock(receivePathsMutex_);
        std::unordered_set<std::string> usedRoots;
        for (const auto& item : offer.items) {
            const std::filesystem::path parsed(item.relativePath);
            auto begin = parsed.begin();
            if (begin == parsed.end()) continue;
            const std::string root = begin->string();
            if (rootRemap.count(root)) continue;
            std::string chosen = root;
            int suffix = 2;
            while (true) {
                auto reserved = reservedReceiveRoots_.find(chosen);
                while (reserved != reservedReceiveRoots_.end() &&
                       reserved->second == transferId && running_) {
                    receivePathsCondition_.wait(reserveLock);
                    reserved = reservedReceiveRoots_.find(chosen);
                }
                if (!running_) {
                    reservationStopped = true;
                    break;
                }
                if (!std::filesystem::exists(receiveBase / chosen) &&
                    !usedRoots.count(chosen) &&
                    reserved == reservedReceiveRoots_.end()) {
                    break;
                }
                chosen = root + " (" + std::to_string(suffix++) + ")";
            }
            if (reservationStopped) break;
            usedRoots.insert(chosen);
            reservedReceiveRoots_[chosen] = transferId;
            reservedRoots.push_back(chosen);
            rootRemap[root] = chosen;
        }
    }
    if (reservationStopped) {
        finishSession(TransferStatus::Cancelled, "Cancelled.");
        closeSock(sock);
        session->socket = kInvalidSocket;
        return;
    }
    struct ReceiveRootGuard {
        std::mutex& mutex;
        std::condition_variable& condition;
        std::unordered_map<std::string, std::string>& reserved;
        const std::vector<std::string>& roots;
        const std::string& transferId;
        ~ReceiveRootGuard() {
            std::lock_guard<std::mutex> lock(mutex);
            for (const auto& root : roots) {
                auto found = reserved.find(root);
                if (found != reserved.end() && found->second == transferId)
                    reserved.erase(found);
            }
            condition.notify_all();
        }
    } receiveRootGuard{
        receivePathsMutex_,
        receivePathsCondition_,
        reservedReceiveRoots_,
        reservedRoots,
        transferId
    };
    auto resolveDest = [&](const std::string& relativePath) {
        std::filesystem::path parsed(relativePath);
        auto begin = parsed.begin();
        if (begin == parsed.end()) return receiveBase / relativePath;
        const std::string root = begin->string();
        std::filesystem::path rest;
        bool first = true;
        for (const auto& part : parsed) {
            if (first) {
                first = false;
                continue;
            }
            rest /= part;
        }
        const auto it = rootRemap.find(root);
        const std::string mapped = it == rootRemap.end() ? root : it->second;
        std::filesystem::path dest = rest.empty()
            ? receiveBase / mapped
            : receiveBase / mapped / rest;
        const auto base = std::filesystem::weakly_canonical(receiveBase);
        const auto canonical = std::filesystem::weakly_canonical(dest);
        if (!isPathWithin(base, canonical)) return std::filesystem::path{};
        return dest;
    };

    {
        std::lock_guard<std::mutex> lock(session->mutex);
        session->progress.status = TransferStatus::Transferring;
    }
    emitProgress(session);
    session->doneBytes = 0;
    std::uint64_t lastReportMs = 0;
    std::uint64_t lastReportBytes = 0;

    bool ok = true;
    std::string failure;
    for (std::size_t index = 0; index < offer.items.size() && ok; ++index) {
        const auto& item = offer.items[index];
        const std::filesystem::path finalPath = resolveDest(item.relativePath);
        if (finalPath.empty()) {
            failure = "Unsafe path rejected: " + item.relativePath;
            ok = false;
            break;
        }
        {
            std::lock_guard<std::mutex> lock(session->mutex);
            session->progress.currentItem = item.relativePath;
        }
        ReceivedFrame headerFrame;
        if (!readFrameTyped(pairingTls->ssl, headerFrame, &session->cancelled) ||
            headerFrame.type != kFrameControl) {
            failure = session->cancelled.load() ? "Cancelled." : "Connection lost.";
            ok = false;
            break;
        }
        auto header = parseJson(headerFrame.payload);
        if (!header || strField(*header, "type") != "item_header" ||
            uintField(*header, "index") != index ||
            strField(*header, "relativePath") != item.relativePath ||
            uintField(*header, "size") != item.size ||
            (header->find("directory") &&
             header->find("directory")->asBool() != item.directory)) {
            failure = "Protocol error.";
            ok = false;
            break;
        }

        if (item.directory) {
            std::error_code ec;
            std::filesystem::create_directories(finalPath, ec);
            if (ec || !std::filesystem::is_directory(finalPath, ec)) {
                failure = "Could not create folder: " + item.relativePath;
                ok = false;
                break;
            }
            JsonValue ready = JsonValue::makeObject();
            ready.object["type"] = JsonValue::makeString("item_ready");
            ready.object["offset"] = JsonValue::makeNumber(0);
            ready.object["prefixSha256"] = JsonValue::makeString("");
            if (!sendControl(pairingTls->ssl, ready, &session->cancelled)) {
                failure = "Connection lost.";
                ok = false;
                break;
            }
            ReceivedFrame doneFrame;
            if (!readFrameTyped(pairingTls->ssl, doneFrame, &session->cancelled) ||
                doneFrame.type != kFrameControl) {
                failure = session->cancelled.load() ? "Cancelled." : "Connection lost.";
                ok = false;
                break;
            }
            JsonValue itemOk = JsonValue::makeObject();
            itemOk.object["type"] = JsonValue::makeString("item_ok");
            itemOk.object["index"] = JsonValue::makeNumber(static_cast<double>(index));
            if (!sendControl(pairingTls->ssl, itemOk, &session->cancelled)) {
                failure = "Connection lost.";
                ok = false;
                break;
            }
            continue;
        }

        const std::filesystem::path partPath = finalPath.string() + ".part";
        std::error_code ec;
        std::filesystem::create_directories(finalPath.parent_path(), ec);
        std::uint64_t offset = 0;
        std::string prefixHash;
        Sha256 hasher;
        if (std::filesystem::exists(partPath, ec) && !std::filesystem::is_directory(partPath, ec)) {
            const auto partSize = std::filesystem::file_size(partPath, ec);
            if (!ec && partSize <= item.size) {
                offset = partSize;
                Sha256 prefixHasher;
                if (offset > 0 && !hashFileRange(partPath, 0, offset, prefixHasher)) {
                    offset = 0;
                } else {
                    hasher = prefixHasher;
                    Sha256 copy = hasher;
                    prefixHash = offset > 0 ? copy.finish() : std::string{};
                    if (offset > 0) {
                        Sha256 verify = hasher;
                        prefixHash = verify.finish();
                    }
                }
            }
        }
        std::ofstream output(partPath, std::ios::binary | std::ios::app);
        if (!output) {
            failure = "Could not create file: " + item.relativePath;
            ok = false;
            break;
        }
        if (offset == 0) {
            output.close();
            output.open(partPath, std::ios::binary | std::ios::trunc);
            if (!output) {
                failure = "Could not create file: " + item.relativePath;
                ok = false;
                break;
            }
        }
        session->doneBytes += offset;

        JsonValue ready = JsonValue::makeObject();
        ready.object["type"] = JsonValue::makeString("item_ready");
        ready.object["offset"] = JsonValue::makeNumber(static_cast<double>(offset));
        ready.object["prefixSha256"] = JsonValue::makeString(prefixHash);
        if (!sendControl(pairingTls->ssl, ready, &session->cancelled)) {
            output.close();
            failure = "Connection lost.";
            ok = false;
            break;
        }

        std::uint64_t receivedInItem = offset;
        bool itemDone = false;
        std::string expectedSha;
        int hashRetries = 0;
        bool itemFinalized = false;
        while (!itemFinalized && ok) {
            itemDone = false;
            while (!itemDone && ok) {
            ReceivedFrame frame;
            if (!readFrameTyped(pairingTls->ssl, frame, &session->cancelled)) {
                failure = session->cancelled.load() ? "Cancelled." : "Connection lost.";
                ok = false;
                break;
            }
            if (frame.type == kFrameData) {
                if (receivedInItem + frame.payload.size() > item.size) {
                    failure = "Receiver got more bytes than expected.";
                    ok = false;
                    break;
                }
                output.write(frame.payload.data(),
                             static_cast<std::streamsize>(frame.payload.size()));
                if (!output) {
                    failure = "Write failed: " + item.relativePath;
                    ok = false;
                    break;
                }
                hasher.update(frame.payload.data(), frame.payload.size());
                receivedInItem += frame.payload.size();
                session->doneBytes += frame.payload.size();
                const std::uint64_t now = nowMs();
                if (now - lastReportMs >= 250) {
                    double bps = session->smoothedBps;
                    if (lastReportMs > 0 && now > lastReportMs) {
                        const double instant =
                            static_cast<double>(session->doneBytes.load() - lastReportBytes) /
                            (static_cast<double>(now - lastReportMs) / 1000.0);
                        bps = session->smoothedBps <= 0 ? instant
                                                        : session->smoothedBps * 0.7 + instant * 0.3;
                    }
                    session->smoothedBps = bps;
                    {
                        std::lock_guard<std::mutex> lock(session->mutex);
                        session->progress.bytesPerSecond = bps;
                        const std::uint64_t done = session->doneBytes.load();
                        session->progress.etaSeconds =
                            bps > 0 && session->progress.totalBytes > done
                                ? static_cast<double>(session->progress.totalBytes - done) / bps
                                : -1.0;
                    }
                    lastReportMs = now;
                    lastReportBytes = session->doneBytes.load();
                    emitProgress(session);
                }
                continue;
            }
            if (frame.type != kFrameControl) {
                failure = "Protocol error.";
                ok = false;
                break;
            }
            auto control = parseJson(frame.payload);
            if (!control) {
                failure = "Protocol error.";
                ok = false;
                break;
            }
            const std::string type = strField(*control, "type");
            if (type == "item_restart") {
                output.close();
                std::filesystem::remove(partPath, ec);
                output.open(partPath, std::ios::binary | std::ios::trunc);
                if (!output) {
                    failure = "Could not restart file.";
                    ok = false;
                    break;
                }
                session->doneBytes -= receivedInItem;
                receivedInItem = 0;
                offset = 0;
                hasher.reset();
                JsonValue readyAgain = JsonValue::makeObject();
                readyAgain.object["type"] = JsonValue::makeString("item_ready");
                readyAgain.object["offset"] = JsonValue::makeNumber(0);
                readyAgain.object["prefixSha256"] = JsonValue::makeString("");
                if (!sendControl(pairingTls->ssl, readyAgain, &session->cancelled)) {
                    failure = "Connection lost.";
                    ok = false;
                    break;
                }
                continue;
            }
            if (type == "item_done") {
                expectedSha = strField(*control, "sha256");
                itemDone = true;
                break;
            }
            failure = "Protocol error.";
            ok = false;
            break;
        }
        output.flush();
        bool outputOk = static_cast<bool>(output);
        output.close();
        outputOk = outputOk && !output.fail();

        if (!ok) break;
        if (!outputOk) {
            failure = "Could not flush received file: " + item.relativePath;
            ok = false;
            break;
        }
        if (receivedInItem != item.size) {
            failure = "Incomplete file: " + item.relativePath;
            ok = false;
            break;
        }
        const std::string actualSha = hasher.finish();
        const bool validExpectedSha =
            expectedSha.size() == 64 &&
            std::all_of(expectedSha.begin(), expectedSha.end(), [](unsigned char ch) {
                return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
            });
        const std::string persistedSha = sha256File(partPath);
        if (!validExpectedSha || actualSha != expectedSha ||
            persistedSha.empty() || persistedSha != expectedSha) {
            JsonValue bad = JsonValue::makeObject();
            bad.object["type"] = JsonValue::makeString("item_bad");
            bad.object["index"] = JsonValue::makeNumber(static_cast<double>(index));
            (void)sendControl(pairingTls->ssl, bad, &session->cancelled);
            if (hashRetries >= 2) {
                failure = "SHA-256 verification failed for " + item.relativePath;
                ok = false;
                break;
            }
            // Retry: drop the corrupt partial file, tell the sender to
            // re-stream this item from byte 0, and keep reading frames.
            ++hashRetries;
            std::filesystem::remove(partPath, ec);
            output.open(partPath, std::ios::binary | std::ios::trunc);
            if (!output) {
                failure = "Could not restart file: " + item.relativePath;
                ok = false;
                break;
            }
            session->doneBytes -= receivedInItem;
            receivedInItem = 0;
            offset = 0;
            hasher.reset();
            expectedSha.clear();
            JsonValue readyAgain = JsonValue::makeObject();
            readyAgain.object["type"] = JsonValue::makeString("item_ready");
            readyAgain.object["offset"] = JsonValue::makeNumber(0);
            readyAgain.object["prefixSha256"] = JsonValue::makeString("");
            if (!sendControl(pairingTls->ssl, readyAgain, &session->cancelled)) {
                failure = "Connection lost.";
                ok = false;
                break;
            }
            continue;
        }
        std::filesystem::remove(finalPath, ec);
        std::filesystem::rename(partPath, finalPath, ec);
        if (ec) {
            failure = "Could not finalize file: " + item.relativePath;
            ok = false;
            break;
        }
        JsonValue itemOk = JsonValue::makeObject();
        itemOk.object["type"] = JsonValue::makeString("item_ok");
        itemOk.object["index"] = JsonValue::makeNumber(static_cast<double>(index));
        if (!sendControl(pairingTls->ssl, itemOk, &session->cancelled)) {
            failure = "Connection lost.";
            ok = false;
            break;
        }
        itemFinalized = true;
        } // while (!itemFinalized && ok)
    }

    if (ok) {
        ReceivedFrame endFrame;
        if (!readFrameTyped(pairingTls->ssl, endFrame, &session->cancelled) ||
            endFrame.type != kFrameControl) {
            ok = false;
            failure = session->cancelled.load() ? "Cancelled." : "Connection lost before completion.";
        } else {
            auto end = parseJson(endFrame.payload);
            if (!end || strField(*end, "type") != "transfer_end") {
                ok = false;
                failure = "Sender did not confirm the end of the transfer.";
            }
        }
    }
    if (ok) {
        JsonValue result = JsonValue::makeObject();
        result.object["type"] = JsonValue::makeString("transfer_result");
        result.object["success"] = JsonValue::makeBool(true);
        (void)sendControl(pairingTls->ssl, result, &never);
        finishSession(TransferStatus::Completed, {});
    } else {
        JsonValue result = JsonValue::makeObject();
        result.object["type"] = JsonValue::makeString("transfer_result");
        result.object["success"] = JsonValue::makeBool(false);
        result.object["message"] = JsonValue::makeString(failure);
        (void)sendControl(pairingTls->ssl, result, &never);
        finishSession(session->cancelled.load() ? TransferStatus::Cancelled
                                                : TransferStatus::Failed,
                      failure.empty() ? "Transfer failed." : failure);
    }
    closeSock(sock);
    session->socket = kInvalidSocket;
}

} // namespace deunic

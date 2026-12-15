#include "android_password_hasher.hpp"

#include "DeUnicSharing.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace deunic::android {
namespace {

constexpr std::size_t kSaltSize = 16;
constexpr std::size_t kHashSize = 32;
constexpr std::uint32_t kIterations = 210000;

using Digest = std::array<std::uint8_t, kHashSize>;

void sha256Of(const void* data, std::size_t size, Digest& out) {
    Sha256 sha;
    sha.update(data, size);
    const std::string hex = sha.finish();
    for (std::size_t i = 0; i < kHashSize; ++i) {
        auto nibble = [](char c) -> std::uint8_t {
            if (c >= '0' && c <= '9') return static_cast<std::uint8_t>(c - '0');
            if (c >= 'a' && c <= 'f') return static_cast<std::uint8_t>(c - 'a' + 10);
            return static_cast<std::uint8_t>(c - 'A' + 10);
        };
        out[i] = static_cast<std::uint8_t>((nibble(hex[i * 2]) << 4) | nibble(hex[i * 2 + 1]));
    }
}

Digest hmacSha256(const std::array<std::uint8_t, 64>& ipad,
                  const std::array<std::uint8_t, 64>& opad,
                  const std::uint8_t* data, std::size_t size) {
    Sha256 inner;
    inner.update(ipad.data(), ipad.size());
    inner.update(data, size);
    Digest innerDigest{};
    {
        const std::string hex = inner.finish();
        auto nibble = [](char c) -> std::uint8_t {
            if (c >= '0' && c <= '9') return static_cast<std::uint8_t>(c - '0');
            if (c >= 'a' && c <= 'f') return static_cast<std::uint8_t>(c - 'a' + 10);
            return static_cast<std::uint8_t>(c - 'A' + 10);
        };
        for (std::size_t i = 0; i < kHashSize; ++i)
            innerDigest[i] = static_cast<std::uint8_t>((nibble(hex[i * 2]) << 4) | nibble(hex[i * 2 + 1]));
    }
    Digest out{};
    Sha256 outer;
    outer.update(opad.data(), opad.size());
    outer.update(innerDigest.data(), innerDigest.size());
    const std::string hex = outer.finish();
    auto nibble = [](char c) -> std::uint8_t {
        if (c >= '0' && c <= '9') return static_cast<std::uint8_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<std::uint8_t>(c - 'a' + 10);
        return static_cast<std::uint8_t>(c - 'A' + 10);
    };
    for (std::size_t i = 0; i < kHashSize; ++i)
        out[i] = static_cast<std::uint8_t>((nibble(hex[i * 2]) << 4) | nibble(hex[i * 2 + 1]));
    return out;
}

Digest pbkdf2HmacSha256(std::string_view password,
                        const std::uint8_t* salt, std::size_t saltSize) {
    std::array<std::uint8_t, 64> ipad{};
    std::array<std::uint8_t, 64> opad{};
    std::array<std::uint8_t, 64> keyBlock{};
    keyBlock.fill(0);
    if (password.size() > 64) {
        Digest hashed{};
        sha256Of(password.data(), password.size(), hashed);
        std::memcpy(keyBlock.data(), hashed.data(), hashed.size());
    } else {
        std::memcpy(keyBlock.data(), password.data(), password.size());
    }
    for (std::size_t i = 0; i < 64; ++i) {
        ipad[i] = static_cast<std::uint8_t>(keyBlock[i] ^ 0x36);
        opad[i] = static_cast<std::uint8_t>(keyBlock[i] ^ 0x5c);
    }

    std::array<std::uint8_t, 64> firstInput{};
    std::memcpy(firstInput.data(), salt, saltSize);
    firstInput[saltSize] = 0;
    firstInput[saltSize + 1] = 0;
    firstInput[saltSize + 2] = 0;
    firstInput[saltSize + 3] = 1;

    Digest u = hmacSha256(ipad, opad, firstInput.data(), saltSize + 4);
    Digest result = u;
    for (std::uint32_t i = 1; i < kIterations; ++i) {
        u = hmacSha256(ipad, opad, u.data(), u.size());
        for (std::size_t j = 0; j < kHashSize; ++j) result[j] ^= u[j];
    }
    return result;
}

std::vector<std::uint8_t> randomBytes(std::size_t size) {
    std::vector<std::uint8_t> result(size);
    FILE* random = std::fopen("/dev/urandom", "rb");
    if (!random || std::fread(result.data(), 1, size, random) != size) {
        if (random) std::fclose(random);
        throw std::runtime_error("Random salt unavailable");
    }
    std::fclose(random);
    return result;
}

} // namespace

PasswordHash AndroidPasswordHasher::hash(std::string_view password) const {
    auto salt = randomBytes(kSaltSize);
    const Digest digest = pbkdf2HmacSha256(password, salt.data(), salt.size());
    PasswordHash result;
    result.salt = salt;
    result.digest.assign(digest.begin(), digest.end());
    return result;
}

bool AndroidPasswordHasher::verify(std::string_view password, const PasswordHash& expected) const {
    if (expected.salt.size() != kSaltSize || expected.digest.size() != kHashSize) return false;
    const Digest actual = pbkdf2HmacSha256(password, expected.salt.data(), expected.salt.size());
    std::uint8_t diff = 0;
    for (std::size_t i = 0; i < kHashSize; ++i) diff |= static_cast<std::uint8_t>(actual[i] ^ expected.digest[i]);
    return diff == 0;
}

} // namespace deunic::android

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace deunic {

struct PasswordHash {
    std::vector<unsigned char> salt;
    std::vector<unsigned char> digest;
};

struct AuthReply {
    bool success;
    std::string message;
};

class UserRepository {
public:
    virtual ~UserRepository() = default;
    virtual bool createUser(std::string_view email, const PasswordHash& hash) = 0;
    virtual std::optional<PasswordHash> findPasswordHash(std::string_view email) const = 0;
};

class PasswordHasher {
public:
    virtual ~PasswordHasher() = default;
    virtual PasswordHash hash(std::string_view password) const = 0;
    virtual bool verify(std::string_view password, const PasswordHash& expected) const = 0;
};

class DeUnicCore {
public:
    DeUnicCore(UserRepository& users, const PasswordHasher& hasher);
    AuthReply authenticate(
        std::string_view method,
        std::string_view email,
        std::string_view password
    ) const;

private:
    UserRepository& users_;
    const PasswordHasher& hasher_;
};

} // namespace deunic

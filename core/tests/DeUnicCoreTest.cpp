#include "DeUnicCore.h"

#include <map>
#include <iostream>
#include <stdexcept>

namespace {

void expect(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

class TestRepository final : public deunic::UserRepository {
public:
    bool createUser(std::string_view email, const deunic::PasswordHash& hash) override {
        return users.emplace(std::string(email), hash).second;
    }
    std::optional<deunic::PasswordHash> findPasswordHash(std::string_view email) const override {
        auto found = users.find(std::string(email));
        return found == users.end() ? std::nullopt : std::optional(found->second);
    }
    std::map<std::string, deunic::PasswordHash> users;
};

class TestHasher final : public deunic::PasswordHasher {
public:
    deunic::PasswordHash hash(std::string_view password) const override {
        return {{1}, std::vector<unsigned char>(password.begin(), password.end())};
    }
    bool verify(std::string_view password, const deunic::PasswordHash& expected) const override {
        return std::vector<unsigned char>(password.begin(), password.end()) == expected.digest;
    }
};
}

int main() {
    try {
        TestRepository users;
        TestHasher hasher;
        deunic::DeUnicCore core(users, hasher);

        expect(core.authenticate("register", " Test@Example.com ", "password123").success,
               "registration should normalize email");
        expect(!core.authenticate("register", "test@example.com", "password123").success,
               "duplicate registration should fail");
        expect(core.authenticate("login", "test@example.com", "password123").success,
               "login should accept normalized email");
        expect(!core.authenticate("login", "test@example.com", "wrongpassword").success,
               "login should reject an incorrect password");
        expect(!core.authenticate("register", "test\t@example.com", "password123").success,
               "email should reject embedded whitespace");
        expect(!core.authenticate("register", "test@example.com", "short").success,
               "registration should reject short passwords");
        expect(!core.authenticate("register", "test@example.com", std::string(1025, 'x')).success,
               "registration should reject oversized passwords");
        expect(!core.authenticate("register", std::string(250, 'a') + "@example.com",
                                  "password123").success,
               "registration should reject oversized email addresses");
        expect(!core.authenticate("unknown", "test@example.com", "password123").success,
               "unknown methods should fail");
    } catch (const std::exception& error) {
        std::cerr << "DeUnicCoreTest failed: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

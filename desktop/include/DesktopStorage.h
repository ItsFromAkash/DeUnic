#pragma once

#include "DeUnicCore.h"

#include <filesystem>

namespace deunic {

class DesktopUserRepository final : public UserRepository {
public:
    explicit DesktopUserRepository(const std::filesystem::path& databasePath);
    bool createUser(std::string_view email, const PasswordHash& hash) override;
    std::optional<PasswordHash> findPasswordHash(std::string_view email) const override;
private:
    std::filesystem::path databasePath_;
};

class DesktopPasswordHasher final : public PasswordHasher {
public:
    PasswordHash hash(std::string_view password) const override;
    bool verify(std::string_view password, const PasswordHash& expected) const override;
};

} // namespace deunic

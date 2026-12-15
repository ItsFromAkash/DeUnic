#pragma once

#include "DeUnicCore.h"

#include <filesystem>
#include <mutex>

struct sqlite3;

namespace deunic {

class DesktopUserRepository final : public UserRepository {
public:
    explicit DesktopUserRepository(const std::filesystem::path& databasePath);
    ~DesktopUserRepository() override;
    bool createUser(std::string_view email, const PasswordHash& hash) override;
    std::optional<PasswordHash> findPasswordHash(std::string_view email) const override;
private:
    std::filesystem::path databasePath_;
    sqlite3* database_ = nullptr;
    mutable std::mutex mutex_;
};

class DesktopPasswordHasher final : public PasswordHasher {
public:
    PasswordHash hash(std::string_view password) const override;
    bool verify(std::string_view password, const PasswordHash& expected) const override;
};

} // namespace deunic

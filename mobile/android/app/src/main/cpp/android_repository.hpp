#pragma once

#include "DeUnicCore.h"

#include <string>

struct sqlite3;

namespace deunic::android {

class AndroidUserRepository final : public UserRepository {
public:
    explicit AndroidUserRepository(std::string database_path);
    ~AndroidUserRepository() override;

    [[nodiscard]] bool createUser(
        std::string_view email,
        const PasswordHash& password_hash
    ) override;
    [[nodiscard]] std::optional<PasswordHash> findPasswordHash(
        std::string_view email
    ) const override;

private:
    std::string database_path_;
};

} // namespace deunic::android

#pragma once

#include "DeUnicCore.h"

namespace deunic::android {

class AndroidPasswordHasher final : public PasswordHasher {
public:
    [[nodiscard]] PasswordHash hash(std::string_view password) const override;
    [[nodiscard]] bool verify(
        std::string_view password,
        const PasswordHash& expected
    ) const override;
};

} // namespace deunic::android

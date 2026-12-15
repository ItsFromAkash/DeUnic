#include "DeUnicCore.h"

#include <algorithm>
#include <cctype>

namespace deunic {
namespace {

std::string normalizeEmail(std::string_view email) {
    std::string value(email);
    const auto first = std::find_if(value.begin(), value.end(),
        [](unsigned char c) { return !std::isspace(c); });
    const auto last = std::find_if(value.rbegin(), value.rend(),
        [](unsigned char c) { return !std::isspace(c); }).base();
    if (first >= last) return {};
    value = std::string(first, last);
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool validEmail(std::string_view email) {
    const auto at = email.find('@');
    if (email.size() > 254 || at == std::string_view::npos || at == 0 ||
        at + 1 >= email.size() ||
        email.find('@', at + 1) != std::string_view::npos) {
        return false;
    }
    return std::none_of(email.begin(), email.end(), [](unsigned char c) {
        return std::isspace(c) != 0;
    });
}

} // namespace

DeUnicCore::DeUnicCore(UserRepository& users, const PasswordHasher& hasher)
    : users_(users), hasher_(hasher) {}

AuthReply DeUnicCore::authenticate(
    std::string_view method,
    std::string_view email,
    std::string_view password
) const {
    const std::string normalized = normalizeEmail(email);
    if (method == "register") {
        if (!validEmail(normalized))
            return {false, "Please enter a valid email address."};
        if (password.size() < 8)
            return {false, "Password must be at least 8 characters."};
        if (password.size() > 1024)
            return {false, "Password is too long."};
        if (!users_.createUser(normalized, hasher_.hash(password)))
            return {false, "An account with this email already exists."};
        return {true, "Account created. You can now sign in."};
    }

    if (method == "login") {
        if (!validEmail(normalized) || password.empty() || password.size() > 1024)
            return {false, "Email or password is incorrect."};
        const auto stored = users_.findPasswordHash(normalized);
        if (!stored || !hasher_.verify(password, *stored))
            return {false, "Email or password is incorrect."};
        return {true, "Welcome! You are signed in."};
    }
    return {false, "Unknown request. Please restart the app."};
}

} // namespace deunic

#include "DesktopStorage.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sqlite3.h>

#include <stdexcept>
#include <string>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

namespace deunic {
namespace {
constexpr int kSaltSize = 16;
constexpr int kDigestSize = 32;
constexpr int kIterations = 210000;

std::vector<unsigned char> derive(std::string_view password,
                                  const std::vector<unsigned char>& salt) {
    std::vector<unsigned char> digest(kDigestSize);
    if (PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
            salt.data(), static_cast<int>(salt.size()), kIterations,
            EVP_sha256(), kDigestSize, digest.data()) != 1)
        throw std::runtime_error("PBKDF2 password derivation failed");
    return digest;
}
} // namespace

DesktopUserRepository::DesktopUserRepository(const std::filesystem::path& path)
    : databasePath_(path) {
    if (!databasePath_.parent_path().empty())
        std::filesystem::create_directories(databasePath_.parent_path());
    if (sqlite3_open_v2(databasePath_.string().c_str(), &database_,
            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
            nullptr) != SQLITE_OK) {
        std::string message = database_ ? sqlite3_errmsg(database_) : "SQLite open failed";
        if (database_) {
            sqlite3_close(database_);
            database_ = nullptr;
        }
        throw std::runtime_error(message);
    }
#if !defined(_WIN32)
    if (::chmod(databasePath_.c_str(), S_IRUSR | S_IWUSR) != 0)
        throw std::runtime_error("Unable to secure the user database file");
#endif
    sqlite3_busy_timeout(database_, 5000);
    char* error = nullptr;
    if (sqlite3_exec(database_,
        "CREATE TABLE IF NOT EXISTS users(id INTEGER PRIMARY KEY,email TEXT NOT NULL UNIQUE COLLATE NOCASE,password_salt BLOB NOT NULL,password_hash BLOB NOT NULL,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);",
        nullptr, nullptr, &error) != SQLITE_OK) {
        std::string message = error ? error : sqlite3_errmsg(database_);
        sqlite3_free(error);
        throw std::runtime_error(message);
    }
}

DesktopUserRepository::~DesktopUserRepository() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (database_) {
        sqlite3_close(database_);
        database_ = nullptr;
    }
}

bool DesktopUserRepository::createUser(std::string_view email, const PasswordHash& hash) {
    std::lock_guard<std::mutex> lock(mutex_);
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_,
        "INSERT INTO users(email,password_salt,password_hash) VALUES(?1,?2,?3) ON CONFLICT(email) DO NOTHING;",
        -1, &statement, nullptr) != SQLITE_OK)
        throw std::runtime_error(sqlite3_errmsg(database_));
    sqlite3_bind_text(statement, 1, email.data(), static_cast<int>(email.size()), SQLITE_TRANSIENT);
    sqlite3_bind_blob(statement, 2, hash.salt.data(), static_cast<int>(hash.salt.size()), SQLITE_TRANSIENT);
    sqlite3_bind_blob(statement, 3, hash.digest.data(), static_cast<int>(hash.digest.size()), SQLITE_TRANSIENT);
    const int result = sqlite3_step(statement);
    sqlite3_finalize(statement);
    if (result != SQLITE_DONE) throw std::runtime_error(sqlite3_errmsg(database_));
    return sqlite3_changes(database_) != 0;
}

std::optional<PasswordHash> DesktopUserRepository::findPasswordHash(std::string_view email) const {
    std::lock_guard<std::mutex> lock(mutex_);
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_,
        "SELECT password_salt,password_hash FROM users WHERE email=?1;",
        -1, &statement, nullptr) != SQLITE_OK)
        throw std::runtime_error(sqlite3_errmsg(database_));
    sqlite3_bind_text(statement, 1, email.data(), static_cast<int>(email.size()), SQLITE_TRANSIENT);
    const int result = sqlite3_step(statement);
    if (result == SQLITE_DONE) {
        sqlite3_finalize(statement);
        return std::nullopt;
    }
    if (result != SQLITE_ROW) {
        sqlite3_finalize(statement);
        throw std::runtime_error(sqlite3_errmsg(database_));
    }
    const auto* salt = static_cast<const unsigned char*>(sqlite3_column_blob(statement, 0));
    const auto* digest = static_cast<const unsigned char*>(sqlite3_column_blob(statement, 1));
    const int saltSize = sqlite3_column_bytes(statement, 0);
    const int digestSize = sqlite3_column_bytes(statement, 1);
    PasswordHash hash;
    if (saltSize > 0) hash.salt.assign(salt, salt + saltSize);
    if (digestSize > 0) hash.digest.assign(digest, digest + digestSize);
    sqlite3_finalize(statement);
    return hash;
}

PasswordHash DesktopPasswordHasher::hash(std::string_view password) const {
    PasswordHash result;
    result.salt.resize(kSaltSize);
    if (RAND_bytes(result.salt.data(), kSaltSize) != 1)
        throw std::runtime_error("Secure random salt generation failed");
    result.digest = derive(password, result.salt);
    return result;
}

bool DesktopPasswordHasher::verify(std::string_view password, const PasswordHash& expected) const {
    if (expected.salt.size() != kSaltSize || expected.digest.size() != kDigestSize)
        return false;
    const auto actual = derive(password, expected.salt);
    return CRYPTO_memcmp(actual.data(), expected.digest.data(), actual.size()) == 0;
}
} // namespace deunic

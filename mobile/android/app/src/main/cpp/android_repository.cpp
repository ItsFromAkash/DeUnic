#include "android_repository.hpp"

#include <sqlite3.h>

#include <filesystem>
#include <stdexcept>
#include <utility>

namespace deunic::android {
namespace {

class Database {
public:
    explicit Database(const std::string& path) {
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        if (sqlite3_open_v2(path.c_str(), &handle_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
            const std::string message =
                handle_ ? sqlite3_errmsg(handle_) : "Unable to open SQLite";
            if (handle_) {
                sqlite3_close(handle_);
                handle_ = nullptr;
            }
            throw std::runtime_error(message);
        }
        sqlite3_busy_timeout(handle_, 5000);
    }
    ~Database() { if (handle_) sqlite3_close(handle_); }
    sqlite3* get() const { return handle_; }
private:
    sqlite3* handle_=nullptr;
};

} // namespace

AndroidUserRepository::AndroidUserRepository(std::string database_path)
    : database_path_(std::move(database_path)) {
    Database database(database_path_);
    char* error=nullptr;
    const char* sql="CREATE TABLE IF NOT EXISTS users (id INTEGER PRIMARY KEY,email TEXT NOT NULL UNIQUE COLLATE NOCASE,password_salt BLOB NOT NULL,password_hash BLOB NOT NULL,created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);";
    if(sqlite3_exec(database.get(),sql,nullptr,nullptr,&error)!=SQLITE_OK){
        std::string message=error?error:"SQLite setup failed";
        sqlite3_free(error);
        throw std::runtime_error(message);
    }
}
AndroidUserRepository::~AndroidUserRepository()=default;

bool AndroidUserRepository::createUser(std::string_view email,const PasswordHash& hash) {
    Database database(database_path_);
    sqlite3_stmt* statement=nullptr;
    if(sqlite3_prepare_v2(database.get(),"INSERT INTO users(email,password_salt,password_hash) VALUES(?1,?2,?3) ON CONFLICT(email) DO NOTHING;",-1,&statement,nullptr)!=SQLITE_OK)
        throw std::runtime_error("Unable to prepare Android user insert");
    sqlite3_bind_text(statement,1,email.data(),static_cast<int>(email.size()),SQLITE_TRANSIENT);
    sqlite3_bind_blob(statement,2,hash.salt.data(),static_cast<int>(hash.salt.size()),SQLITE_TRANSIENT);
    sqlite3_bind_blob(statement,3,hash.digest.data(),static_cast<int>(hash.digest.size()),SQLITE_TRANSIENT);
    const int step=sqlite3_step(statement);
    sqlite3_finalize(statement);
    if(step!=SQLITE_DONE) throw std::runtime_error("Unable to save Android user");
    return sqlite3_changes(database.get())!=0;
}

std::optional<PasswordHash> AndroidUserRepository::findPasswordHash(std::string_view email) const {
    Database database(database_path_);
    sqlite3_stmt* statement=nullptr;
    if(sqlite3_prepare_v2(database.get(),"SELECT password_salt,password_hash FROM users WHERE email=?1;",-1,&statement,nullptr)!=SQLITE_OK)
        throw std::runtime_error("Unable to prepare Android user lookup");
    sqlite3_bind_text(statement,1,email.data(),static_cast<int>(email.size()),SQLITE_TRANSIENT);
    const int step=sqlite3_step(statement);
    if(step==SQLITE_DONE){ sqlite3_finalize(statement); return std::nullopt; }
    if(step!=SQLITE_ROW){ sqlite3_finalize(statement); throw std::runtime_error("Unable to read Android user"); }
    const auto* salt = static_cast<const unsigned char*>(sqlite3_column_blob(statement, 0));
    const auto* digest = static_cast<const unsigned char*>(sqlite3_column_blob(statement, 1));
    const int salt_size = sqlite3_column_bytes(statement, 0);
    const int digest_size = sqlite3_column_bytes(statement, 1);
    PasswordHash result;
    if (salt_size > 0) result.salt.assign(salt, salt + salt_size);
    if (digest_size > 0) result.digest.assign(digest, digest + digest_size);
    sqlite3_finalize(statement);
    return result;
}

} // namespace deunic::android

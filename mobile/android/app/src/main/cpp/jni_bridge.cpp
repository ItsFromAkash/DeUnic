#include "DeUnicCore.h"
#include "android_password_hasher.hpp"
#include "android_repository.hpp"

#include <jni.h>
#include <android/log.h>

#include <stdexcept>
#include <string>
#include <string_view>

namespace {

class JavaString {
public:
    JavaString(JNIEnv* env, jstring value) : env_(env), value_(value) {
        if (value_ == nullptr) {
            throw std::invalid_argument("Authentication argument is missing");
        }
        characters_ = env_->GetStringUTFChars(value_, nullptr);
        if (characters_ == nullptr) {
            throw std::runtime_error("Unable to read authentication argument");
        }
    }

    ~JavaString() {
        if (characters_ != nullptr) {
            env_->ReleaseStringUTFChars(value_, characters_);
        }
    }

    std::string copy() const {
        const jsize length = env_->GetStringUTFLength(value_);
        return std::string(characters_, static_cast<std::size_t>(length));
    }

    JavaString(const JavaString&) = delete;
    JavaString& operator=(const JavaString&) = delete;

private:
    JNIEnv* env_;
    jstring value_;
    const char* characters_ = nullptr;
};

std::string from_java(JNIEnv* env, jstring value) {
    return JavaString(env, value).copy();
}

std::string json_string(std::string_view value) {
    std::string out;
    constexpr char hex[] = "0123456789abcdef";
    for (const unsigned char character : value) {
        switch (character) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (character < 0x20) {
                    out += "\\u00";
                    out += hex[character >> 4];
                    out += hex[character & 0x0f];
                } else {
                    out += static_cast<char>(character);
                }
        }
    }
    return out;
}

} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_deunic_app_DeUnicNative_authenticate(
    JNIEnv* env,
    jobject,
    jstring database_path,
    jstring method,
    jstring email,
    jstring password
) {
    try{
        const std::string path = from_java(env, database_path);
        const std::string auth_method = from_java(env, method);
        const std::string auth_email = from_java(env, email);
        const std::string auth_password = from_java(env, password);
        deunic::android::AndroidUserRepository users(path);
        deunic::android::AndroidPasswordHasher hasher;
        deunic::DeUnicCore auth(users,hasher);
        const auto result = auth.authenticate(auth_method, auth_email, auth_password);
        const std::string reply =
            std::string("{\"success\":") + (result.success ? "true" : "false") +
            ",\"message\":\"" + json_string(result.message) + "\"}";
        return env->NewStringUTF(reply.c_str());
    }catch(const std::exception& error){
        __android_log_print(ANDROID_LOG_ERROR,"DeUnic","Native auth failed: %s",error.what());
        constexpr char reply[] =
            "{\"success\":false,\"message\":\"Native service error.\"}";
        return env->NewStringUTF(reply);
    }
}

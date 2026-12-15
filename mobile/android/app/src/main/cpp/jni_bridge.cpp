#include "DeUnicCore.h"
#include "DeUnicSharing.h"
#include "DeUnicTransfer.h"
#include "android_password_hasher.hpp"
#include "android_repository.hpp"

#include <jni.h>
#include <android/log.h>

#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

class JavaString {
public:
    JavaString(JNIEnv* env, jstring value) : env_(env), value_(value) {
        if (value_ == nullptr) {
            throw std::invalid_argument("Native argument is missing");
        }
        characters_ = env_->GetStringUTFChars(value_, nullptr);
        if (characters_ == nullptr) {
            throw std::runtime_error("Unable to read native argument");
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

std::string fromJava(JNIEnv* env, jstring value) {
    return JavaString(env, value).copy();
}

std::vector<std::string> fromJavaArray(JNIEnv* env, jobjectArray value) {
    std::vector<std::string> result;
    if (value == nullptr) return result;
    const jsize length = env->GetArrayLength(value);
    for (jsize i = 0; i < length; ++i) {
        auto* element = static_cast<jstring>(env->GetObjectArrayElement(value, i));
        if (element) {
            result.push_back(fromJava(env, element));
            env->DeleteLocalRef(element);
        }
    }
    return result;
}

std::string jsonString(std::string_view value) {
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

jstring toJava(JNIEnv* env, const std::string& value) {
    return env->NewStringUTF(value.c_str());
}

// ---- Sharing singleton ----

struct SharingRuntime {
    std::mutex mutex;
    std::unique_ptr<deunic::LanDiscovery> discovery;
    std::unique_ptr<deunic::TransferManager> manager;
    std::map<std::string, deunic::SharingDevice> manualPeers;
    bool started = false;
    std::string lastError;
};

SharingRuntime& runtime() {
    static SharingRuntime instance;
    return instance;
}

JavaVM* gVm = nullptr;
jobject gBridge = nullptr;
jmethodID gOnNativeEvent = nullptr;
std::mutex gBridgeMutex;

void deliverEventToJava(const std::string& eventJson) {
    jobject bridge = nullptr;
    jmethodID method = nullptr;
    JavaVM* vm = nullptr;
    {
        std::lock_guard<std::mutex> lock(gBridgeMutex);
        bridge = gBridge;
        method = gOnNativeEvent;
        vm = gVm;
    }
    if (!bridge || !vm || !method) return;
    JNIEnv* env = nullptr;
    bool attached = false;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
        attached = true;
    }
    jstring payload = env->NewStringUTF(eventJson.c_str());
    if (payload) {
        env->CallVoidMethod(bridge, method, payload);
        env->DeleteLocalRef(payload);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (attached) vm->DetachCurrentThread();
}

std::string deviceJson(const deunic::SharingDevice& device, bool paired) {
    std::string out = "{\"id\":\"" + jsonString(device.id) +
                      "\",\"name\":\"" + jsonString(device.name) +
                      "\",\"platform\":\"" + jsonString(device.platform) +
                      "\",\"address\":\"" + jsonString(device.address) +
                      "\",\"transferPort\":" + std::to_string(device.transferPort) +
                      ",\"fingerprint\":\"" + jsonString(device.fingerprint) +
                      "\",\"paired\":" + (paired ? "true" : "false") + "}";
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
        const std::string path = fromJava(env, database_path);
        const std::string auth_method = fromJava(env, method);
        const std::string auth_email = fromJava(env, email);
        const std::string auth_password = fromJava(env, password);
        deunic::android::AndroidUserRepository users(path);
        deunic::android::AndroidPasswordHasher hasher;
        deunic::DeUnicCore auth(users,hasher);
        const auto result = auth.authenticate(auth_method, auth_email, auth_password);
        const std::string reply =
            std::string("{\"success\":") + (result.success ? "true" : "false") +
            ",\"message\":\"" + jsonString(result.message) + "\"}";
        return env->NewStringUTF(reply.c_str());
    }catch(const std::exception& error){
        __android_log_print(ANDROID_LOG_ERROR,"DeUnic","Native auth failed: %s",error.what());
        constexpr char reply[] =
            "{\"success\":false,\"message\":\"Native service error.\"}";
        return env->NewStringUTF(reply);
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_deunic_app_DeUnicNative_setEventBridge(JNIEnv* env, jobject, jobject bridge) {
    std::lock_guard<std::mutex> lock(gBridgeMutex);
    env->GetJavaVM(&gVm);
    if (gBridge) {
        env->DeleteGlobalRef(gBridge);
        gBridge = nullptr;
        gOnNativeEvent = nullptr;
    }
    if (bridge) {
        gBridge = env->NewGlobalRef(bridge);
        jclass clazz = env->GetObjectClass(bridge);
        if (clazz) {
            gOnNativeEvent = env->GetMethodID(clazz, "onNativeEvent", "(Ljava/lang/String;)V");
            env->DeleteLocalRef(clazz);
        }
    }
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_deunic_app_DeUnicNative_startSharing(
    JNIEnv* env,
    jobject,
    jstring dataDir,
    jstring receiveDir,
    jstring deviceName,
    jstring platform
) {
    try {
        const std::string data = fromJava(env, dataDir);
        const std::string receive = fromJava(env, receiveDir);
        const std::string name = fromJava(env, deviceName);
        const std::string plat = fromJava(env, platform);
        auto& rt = runtime();
        std::lock_guard<std::mutex> lock(rt.mutex);
        if (!rt.started) {
            deunic::TransferManager::Config config;
            config.dataDir = data;
            config.deviceName = name.empty() ? "DeUnic Android" : name;
            config.platform = plat.empty() ? "Android" : plat;
            config.receiveDir = receive;
            config.listenPort = 47778;
            rt.manager = std::make_unique<deunic::TransferManager>(config);
            rt.discovery = std::make_unique<deunic::LanDiscovery>();
            rt.discovery->setOnDevicesChanged([] {
                deliverEventToJava("{\"kind\":\"devices_changed\"}");
            });
            rt.discovery->start(rt.manager->identity().deviceId,
                                rt.manager->config().deviceName,
                                rt.manager->config().platform,
                                47778,
                                rt.manager->identity().fingerprint);
            auto* discoveryPtr = rt.discovery.get();
            rt.manager->setDeviceResolver([discoveryPtr](const std::string& deviceId) {
                return discoveryPtr->findDevice(deviceId);
            });
            rt.manager->start([](const deunic::TransferEvent& event) {
                deliverEventToJava(deunic::transferEventJson(event));
            });
            rt.started = true;
        }
        const auto& identity = rt.manager->identity();
        const std::string reply =
            "{\"success\":true,\"deviceId\":\"" + jsonString(identity.deviceId) +
            "\",\"deviceName\":\"" + jsonString(rt.manager->config().deviceName) +
            "\",\"platform\":\"" + jsonString(rt.manager->config().platform) +
            "\",\"fingerprint\":\"" + jsonString(identity.fingerprint) +
            "\",\"receiveDir\":\"" + jsonString(rt.manager->config().receiveDir.generic_string()) +
            "\"}";
        return toJava(env, reply);
    } catch (const std::exception& error) {
        __android_log_print(ANDROID_LOG_ERROR, "DeUnic", "startSharing failed: %s", error.what());
        return toJava(env, "{\"success\":false,\"message\":\"Sharing failed to start.\"}");
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_deunic_app_DeUnicNative_stopSharing(JNIEnv*, jobject) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (rt.manager) rt.manager->stop();
    if (rt.discovery) rt.discovery->stop();
    rt.manager.reset();
    rt.discovery.reset();
    rt.manualPeers.clear();
    rt.started = false;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_deunic_app_DeUnicNative_listDevices(JNIEnv* env, jobject) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    std::map<std::string, deunic::SharingDevice> merged;
    if (rt.discovery) {
        for (const auto& device : rt.discovery->devices())
            merged[device.id] = device;
    }
    for (const auto& [id, device] : rt.manualPeers)
        merged[id] = device;
    std::string out = "{\"devices\":[";
    bool first = true;
    for (const auto& [id, device] : merged) {
        if (!first) out += ',';
        first = false;
        const bool paired = rt.manager ? rt.manager->isPaired(id) : false;
        out += deviceJson(device, paired);
    }
    out += "]}";
    return toJava(env, out);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_deunic_app_DeUnicNative_probeManual(JNIEnv* env, jobject, jstring address, jint port) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (!rt.manager) return toJava(env, "{\"success\":false,\"message\":\"Sharing not started.\"}");
    const std::string addr = fromJava(env, address);
    deunic::SharingDevice device;
    const std::uint16_t usePort = port > 0 && port <= 65535
        ? static_cast<std::uint16_t>(port) : 47778;
    if (!rt.manager->probeManualPeer(addr, usePort, device))
        return toJava(env, "{\"success\":false,\"message\":\"Could not reach device.\"}");
    rt.manager->addManualPeer(device);
    rt.manualPeers[device.id] = device;
    const std::string out = "{\"success\":true,\"device\":" +
        deviceJson(device, rt.manager->isPaired(device.id)) + "}";
    return toJava(env, out);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_deunic_app_DeUnicNative_sendFiles(
    JNIEnv* env, jobject, jobjectArray paths, jobjectArray deviceIds) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (!rt.manager) return toJava(env, "{\"success\":false,\"transferIds\":[]}");
    std::vector<std::filesystem::path> fsPaths;
    for (const auto& path : fromJavaArray(env, paths)) fsPaths.emplace_back(path);
    std::string out = "{\"success\":false,\"transferIds\":[";
    bool any = false;
    bool first = true;
    for (const auto& deviceId : fromJavaArray(env, deviceIds)) {
        const std::string id = rt.manager->sendTo(deviceId, fsPaths);
        if (!id.empty()) {
            any = true;
            if (!first) out += ',';
            first = false;
            out += '"' + jsonString(id) + '"';
        }
    }
    out += std::string("]}");
    if (any) {
        out.replace(out.find("\"success\":false"), std::string("\"success\":false").size(),
                    "\"success\":true");
    }
    return toJava(env, out);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_deunic_app_DeUnicNative_cancelTransfer(JNIEnv* env, jobject, jstring transferId) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (!rt.manager) return JNI_FALSE;
    return rt.manager->cancelTransfer(fromJava(env, transferId)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_deunic_app_DeUnicNative_retryTransfer(JNIEnv* env, jobject, jstring transferId) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (!rt.manager) return JNI_FALSE;
    return rt.manager->retryTransfer(fromJava(env, transferId)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_deunic_app_DeUnicNative_listTransfers(JNIEnv* env, jobject) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    std::string out = "{\"transfers\":[";
    bool first = true;
    if (rt.manager) {
        for (const auto& progress : rt.manager->transfers()) {
            if (!first) out += ',';
            first = false;
            out += deunic::transferProgressJson(progress);
        }
    }
    out += "]}";
    return toJava(env, out);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_deunic_app_DeUnicNative_listIncoming(JNIEnv* env, jobject) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    std::string out = "{\"offers\":[";
    bool first = true;
    if (rt.manager) {
        for (const auto& offer : rt.manager->pendingIncoming()) {
            if (!first) out += ',';
            first = false;
            out += deunic::incomingOfferJson(offer);
        }
    }
    out += "]}";
    return toJava(env, out);
}

extern "C" JNIEXPORT void JNICALL
Java_com_deunic_app_DeUnicNative_respondIncoming(
    JNIEnv* env, jobject, jstring incomingId, jboolean accept) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (rt.manager) rt.manager->respondIncoming(fromJava(env, incomingId), accept == JNI_TRUE);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_deunic_app_DeUnicNative_requestPairing(JNIEnv* env, jobject, jstring deviceId) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (!rt.manager) return JNI_FALSE;
    return rt.manager->requestPairing(fromJava(env, deviceId)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_deunic_app_DeUnicNative_respondPairing(
    JNIEnv* env, jobject, jstring incomingId, jboolean accept) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (rt.manager) rt.manager->respondPairing(fromJava(env, incomingId), accept == JNI_TRUE);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_deunic_app_DeUnicNative_unpair(JNIEnv* env, jobject, jstring deviceId) {
    auto& rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (!rt.manager) return JNI_FALSE;
    return rt.manager->unpair(fromJava(env, deviceId)) ? JNI_TRUE : JNI_FALSE;
}

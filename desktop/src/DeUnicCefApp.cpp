#include "DeUnicCefApp.h"

#include "DesktopStorage.h"
#include "FileDialog.h"
#include "cef_browser.h"
#include "cef_browser_view.h"
#include "cef_command_line.h"
#include "cef_display_handler.h"
#include "cef_fill_layout.h"
#include "cef_load_handler.h"
#include "cef_parser.h"
#include "cef_request_handler.h"
#include "cef_task.h"
#include "cef_values.h"
#include "cef_window.h"

#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <iostream>
#include <chrono>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <sstream>

#if defined(__linux__)
#include <gtk/gtk.h>
#include <unistd.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

#if defined(__linux__)
// The window icon must be applied to the CefWindow (the top-level window),
// never to the browser: during CefBrowserView creation the browser host's
// window handle is not yet the top-level GtkWindow, and feeding that child
// widget to gtk_window_set_icon_from_file segfaulted in GTK (verified in a
// coredump: gtk_window_set_icon <- applyWindowIcon <- OnAfterCreated).
// GTK_IS_WINDOW also guards the handle type before any GTK call.
void applyWindowIcon(CefRefPtr<CefWindow> window) {
    if (!window) return;
    const auto handle = reinterpret_cast<void*>(window->GetWindowHandle());
    if (!handle || !GTK_IS_WINDOW(handle)) return;
    char exePath[4096]{};
    const ssize_t length = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (length <= 0) return;
    exePath[length] = '\0';
    const auto iconPath =
        (std::filesystem::path(exePath).parent_path() / "unic.png").string();
    std::error_code ec;
    if (!std::filesystem::exists(iconPath, ec)) return;
    GError* error = nullptr;
    gtk_window_set_icon_from_file(
        GTK_WINDOW(handle), iconPath.c_str(), &error);
    if (error) g_error_free(error);
}
#endif

constexpr cef_color_t kAppBackgroundColor = CefColorSetARGB(255, 10, 10, 10);

std::string makeFileUrl(const std::filesystem::path& path) {
    std::string filePath = std::filesystem::absolute(path).generic_string();
#ifdef _WIN32
    if (filePath.size() > 1 && filePath[1] == ':')
        filePath.insert(filePath.begin(), '/');
#endif
    constexpr char hex[] = "0123456789ABCDEF";
    std::string url = "file://";
    if (filePath.empty() || filePath.front() != '/')
        url += '/';
    for (const unsigned char character : filePath) {
        const bool unreserved = std::isalnum(character) != 0 ||
            character == '-' || character == '_' || character == '.' ||
            character == '~' || character == '/' || character == ':';
        if (unreserved) {
            url += static_cast<char>(character);
        } else {
            url += '%';
            url += hex[character >> 4];
            url += hex[character & 0x0f];
        }
    }
    return url;
}

#if defined(__linux__)
bool isUtilityProcess(const CefMainArgs& args) {
    for (int index = 1; index < args.argc; ++index) {
        const std::string_view argument(args.argv[index]);
        if (argument == "--type=utility")
            return true;
        if (argument == "--type" && index + 1 < args.argc &&
            std::string_view(args.argv[index + 1]) == "utility")
            return true;
    }
    return false;
}

std::string deviceDisplayName() {
    char host[256]{};
    if (::gethostname(host, sizeof(host) - 1) == 0 && host[0] != '\0')
        return host;
    return "DeUnic Linux";
}
#elif defined(_WIN32)
std::string deviceDisplayName() {
    char host[256]{};
    DWORD size = sizeof(host);
    if (::GetComputerNameA(host, &size) && host[0] != '\0')
        return host;
    return "DeUnic Windows";
}
#else
std::string deviceDisplayName() { return "DeUnic Device"; }
#endif

std::string cefWriteJson(CefRefPtr<CefDictionaryValue> dictionary) {
    CefRefPtr<CefValue> value = CefValue::Create();
    value->SetDictionary(dictionary);
    return CefWriteJSON(value, JSON_WRITER_DEFAULT);
}

CefRefPtr<CefDictionaryValue> deviceToDictionary(const deunic::SharingDevice& device,
                                                  bool paired) {
    CefRefPtr<CefDictionaryValue> item = CefDictionaryValue::Create();
    item->SetString("id", device.id);
    item->SetString("name", device.name);
    item->SetString("platform", device.platform);
    item->SetString("address", device.address);
    item->SetInt("transferPort", device.transferPort);
    item->SetString("fingerprint", device.fingerprint);
    item->SetBool("paired", paired);
    return item;
}

std::vector<std::string> stringListField(CefRefPtr<CefDictionaryValue> object,
                                         const char* key) {
    std::vector<std::string> result;
    CefRefPtr<CefListValue> list = object->GetList(key);
    if (!list) return result;
    for (size_t i = 0; i < list->GetSize(); ++i)
        result.push_back(list->GetString(i).ToString());
    return result;
}

std::filesystem::path homeDirectory() {
#if defined(_WIN32)
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    return home ? std::filesystem::path(home) : std::filesystem::current_path();
}

class CompleteAuthTask final : public CefTask {
public:
    CompleteAuthTask(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback,
                     deunic::AuthReply result)
        : callback_(std::move(callback)), result_(std::move(result)) {}
    void Execute() override {
        CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
        reply->SetBool("success", result_.success);
        reply->SetString("message", result_.message);
        callback_->Success(cefWriteJson(reply));
    }
private:
    CefRefPtr<CefMessageRouterBrowserSide::Callback> callback_;
    deunic::AuthReply result_;
    IMPLEMENT_REFCOUNTING(CompleteAuthTask);
};

class FailedAuthTask final : public CefTask {
public:
    explicit FailedAuthTask(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback)
        : callback_(std::move(callback)) {}
    void Execute() override {
        callback_->Failure(-3, "Native authentication failed");
    }
private:
    CefRefPtr<CefMessageRouterBrowserSide::Callback> callback_;
    IMPLEMENT_REFCOUNTING(FailedAuthTask);
};

class AsyncAuthTask final : public CefTask {
public:
    AsyncAuthTask(deunic::DeUnicCore& core,
                  std::string method,
                  std::string email,
                  std::string password,
                  CefRefPtr<CefMessageRouterBrowserSide::Callback> callback)
        : core_(core),
          method_(std::move(method)),
          email_(std::move(email)),
          password_(std::move(password)),
          callback_(std::move(callback)) {}
    void Execute() override {
        try {
            const deunic::AuthReply result =
                core_.authenticate(method_, email_, password_);
            CefPostTask(TID_UI, new CompleteAuthTask(callback_, result));
        } catch (const std::exception&) {
            CefPostTask(TID_UI, new FailedAuthTask(callback_));
        }
    }
private:
    deunic::DeUnicCore& core_;
    std::string method_;
    std::string email_;
    std::string password_;
    CefRefPtr<CefMessageRouterBrowserSide::Callback> callback_;
    IMPLEMENT_REFCOUNTING(AsyncAuthTask);
};

class CompleteJsonTask final : public CefTask {
public:
    CompleteJsonTask(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback,
                     std::string json, bool success)
        : callback_(std::move(callback)), json_(std::move(json)), success_(success) {}
    void Execute() override {
        if (success_)
            callback_->Success(json_);
        else
            callback_->Failure(-5, json_);
    }
private:
    CefRefPtr<CefMessageRouterBrowserSide::Callback> callback_;
    std::string json_;
    bool success_;
    IMPLEMENT_REFCOUNTING(CompleteJsonTask);
};


class DeliverEventsTask final : public CefTask {
public:
    explicit DeliverEventsTask(DeUnicSharingStatePtr state) : state_(std::move(state)) {}
    void Execute() override {
        std::vector<std::string> events;
        CefRefPtr<CefBrowser> browser;
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            browser = state_->browser;
            if (!browser || state_->pendingEvents.empty()) return;
            events = std::move(state_->pendingEvents);
            state_->pendingEvents.clear();
        }
        CefRefPtr<CefFrame> frame = browser->GetMainFrame();
        if (!frame) return;
        for (const auto& json : events) {
            frame->ExecuteJavaScript(
                "window.__deunicNativeEvent(" + json + ");", "", 0);
        }
    }
private:
    DeUnicSharingStatePtr state_;
    IMPLEMENT_REFCOUNTING(DeliverEventsTask);
};

} // namespace

void DeUnicPushSharingEvent(const DeUnicSharingStatePtr& state, const std::string& eventJson) {
    if (!state) return;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->pendingEvents.push_back(eventJson);
    }
    CefPostTask(TID_UI, new DeliverEventsTask(state));
}

class DeUnicCefApp::Client final : public CefClient,
                                   public CefLifeSpanHandler,
                                   public CefLoadHandler,
                                   public CefDisplayHandler,
                                   public CefRequestHandler,
                                   public CefMessageRouterBrowserSide::Handler {
public:
    Client(deunic::DeUnicCore& core,
           deunic::LanDiscovery* discovery,
           deunic::TransferManager* manager,
           DeUnicSharingStatePtr state,
           std::string appUrl)
        : core_(core), discovery_(discovery), manager_(manager),
          state_(std::move(state)), appUrl_(std::move(appUrl)) {
        CefMessageRouterConfig config;
        router_ = CefMessageRouterBrowserSide::Create(config);
        router_->AddHandler(this, false);
    }
    ~Client() override { router_->RemoveHandler(this); }
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override {
        ++browserCount_;
        if (state_) {
            {
                std::lock_guard<std::mutex> lock(state_->mutex);
                state_->browser = browser;
            }
            CefPostTask(TID_UI, new DeliverEventsTask(state_));
        }
    }
    bool OnBeforeBrowse(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>,
                        CefRefPtr<CefRequest> request, bool, bool) override {
        return request->GetURL().ToString() != appUrl_;
    }
    void OnLoadEnd(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                   int statusCode) override {
        if (frame->IsMain()) {
            std::clog << "CEF loaded " << frame->GetURL().ToString()
                      << " (status " << statusCode << ')' << std::endl;
        }
    }
    void OnLoadError(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                     ErrorCode errorCode, const CefString& errorText,
                     const CefString& failedUrl) override {
        if (frame->IsMain()) {
            std::cerr << "CEF load error " << errorCode << ": "
                      << errorText.ToString() << " ["
                      << failedUrl.ToString() << ']' << std::endl;
        }
    }
    bool OnConsoleMessage(CefRefPtr<CefBrowser>, cef_log_severity_t,
                          const CefString& message, const CefString& source,
                          int line) override {
        std::cerr << "CEF console " << source.ToString() << ':' << line
                  << ": " << message.ToString() << std::endl;
        return false;
    }
    void OnBeforeClose(CefRefPtr<CefBrowser> browser) override {
        router_->OnBeforeClose(browser);
        if (state_) {
            std::lock_guard<std::mutex> lock(state_->mutex);
            if (state_->browser && state_->browser->IsSame(browser))
                state_->browser = nullptr;
        }
        if (--browserCount_ == 0)
            CefQuitMessageLoop();
    }
    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  CefProcessId source,
                                  CefRefPtr<CefProcessMessage> message) override {
        return router_->OnProcessMessageReceived(browser, frame, source, message);
    }
    bool OnQuery(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, int64_t,
                 const CefString& request, bool,
                 CefRefPtr<CefMessageRouterBrowserSide::Callback> callback) override {
        CefRefPtr<CefValue> value = CefParseJSON(request, JSON_PARSER_RFC);
        if (!value || value->GetType() != VTYPE_DICTIONARY) {
            callback->Failure(-1, "Invalid request JSON");
            return true;
        }
        CefRefPtr<CefDictionaryValue> requestObject = value->GetDictionary();
        const auto method = requestObject->GetString("method").ToString();

        if (method.rfind("sharing_", 0) == 0 || method.rfind("pick_", 0) == 0 ||
            method.rfind("respond_", 0) == 0) {
            if (!manager_) {
                callback->Failure(-4, "Local sharing service is unavailable");
                return true;
            }
            handleSharingQuery(method, requestObject, callback);
            return true;
        }

        const auto email = requestObject->GetString("email").ToString();
        const auto password = requestObject->GetString("password").ToString();
        if ((method != "login" && method != "register") ||
            email.size() > 254 || password.size() > 1024) {
            callback->Failure(-2, "Invalid authentication request");
            return true;
        }

        CefPostTask(TID_IO,
            new AsyncAuthTask(core_, method, email, password, callback));
        return true;
    }

private:
    void replyBool(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback, bool ok) {
        CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
        reply->SetBool("success", ok);
        callback->Success(cefWriteJson(reply));
    }

    void handleSharingQuery(const std::string& method,
                            CefRefPtr<CefDictionaryValue> requestObject,
                            CefRefPtr<CefMessageRouterBrowserSide::Callback> callback) {
        if (method == "sharing_start" || method == "sharing_stop") {
            if (method == "sharing_stop") {
                if (discovery_) discovery_->stop();
                manager_->stop();
            }
            CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
            const auto& identity = manager_->identity();
            reply->SetString("deviceId", identity.deviceId);
            reply->SetString("deviceName", manager_->config().deviceName);
            reply->SetString("platform", manager_->config().platform);
            reply->SetString("fingerprint", identity.fingerprint);
            reply->SetString("receiveDir", manager_->receiveDir().generic_string());
            reply->SetBool("success", true);
            callback->Success(cefWriteJson(reply));
            return;
        }
        if (method == "sharing_devices") {
            std::map<std::string, deunic::SharingDevice> merged;
            if (discovery_) {
                for (const auto& device : discovery_->devices())
                    merged[device.id] = device;
            }
            CefRefPtr<CefListValue> devices = CefListValue::Create();
            size_t index = 0;
            for (const auto& [id, device] : merged) {
                devices->SetDictionary(index++, deviceToDictionary(device, manager_->isPaired(id)));
            }
            CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
            reply->SetList("devices", devices);
            callback->Success(cefWriteJson(reply));
            return;
        }
        if (method == "sharing_send") {
            const auto paths = stringListField(requestObject, "paths");
            const auto deviceIds = stringListField(requestObject, "deviceIds");
            CefRefPtr<CefListValue> transferIds = CefListValue::Create();
            size_t index = 0;
            std::vector<std::filesystem::path> fsPaths;
            for (const auto& pathText : paths) fsPaths.emplace_back(pathText);
            for (const auto& deviceId : deviceIds) {
                const std::string id = manager_->sendTo(deviceId, fsPaths);
                if (!id.empty()) transferIds->SetString(index++, id);
            }
            CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
            reply->SetList("transferIds", transferIds);
            reply->SetBool("success", index > 0);
            callback->Success(cefWriteJson(reply));
            return;
        }
        if (method == "sharing_cancel") {
            replyBool(callback, manager_->cancelTransfer(
                requestObject->GetString("transferId").ToString()));
            return;
        }
        if (method == "sharing_retry") {
            replyBool(callback, manager_->retryTransfer(
                requestObject->GetString("transferId").ToString()));
            return;
        }
        if (method == "sharing_dismiss") {
            replyBool(callback, manager_->dismissTransfer(
                requestObject->GetString("transferId").ToString()));
            return;
        }
        if (method == "sharing_clear_finished") {
            CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
            reply->SetBool("success", true);
            reply->SetInt("removed",
                         static_cast<int>(manager_->clearFinishedTransfers()));
            callback->Success(cefWriteJson(reply));
            return;
        }
        if (method == "sharing_transfers") {
            CefRefPtr<CefListValue> transfers = CefListValue::Create();
            size_t index = 0;
            for (const auto& progress : manager_->transfers()) {
                CefRefPtr<CefValue> parsed = CefParseJSON(
                    deunic::transferProgressJson(progress), JSON_PARSER_RFC);
                if (parsed && parsed->GetType() == VTYPE_DICTIONARY)
                    transfers->SetDictionary(index++, parsed->GetDictionary());
            }
            CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
            reply->SetList("transfers", transfers);
            callback->Success(cefWriteJson(reply));
            return;
        }
        if (method == "sharing_incoming") {
            CefRefPtr<CefListValue> offers = CefListValue::Create();
            size_t index = 0;
            for (const auto& offer : manager_->pendingIncoming()) {
                CefRefPtr<CefValue> parsed = CefParseJSON(
                    deunic::incomingOfferJson(offer), JSON_PARSER_RFC);
                if (parsed && parsed->GetType() == VTYPE_DICTIONARY)
                    offers->SetDictionary(index++, parsed->GetDictionary());
            }
            CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
            reply->SetList("offers", offers);
            callback->Success(cefWriteJson(reply));
            return;
        }
        if (method == "respond_incoming") {
            manager_->respondIncoming(
                requestObject->GetString("incomingId").ToString(),
                requestObject->GetBool("accept"));
            replyBool(callback, true);
            return;
        }
        if (method == "sharing_pair") {
            replyBool(callback, manager_->requestPairing(
                requestObject->GetString("deviceId").ToString()));
            return;
        }
        if (method == "respond_pairing") {
            manager_->respondPairing(
                requestObject->GetString("incomingId").ToString(),
                requestObject->GetBool("accept"));
            replyBool(callback, true);
            return;
        }
        if (method == "sharing_unpair") {
            replyBool(callback, manager_->unpair(
                requestObject->GetString("deviceId").ToString()));
            return;
        }
        if (method == "sharing_set_receive_dir") {
            const std::string path = requestObject->GetString("path").ToString();
            std::string error;
            const bool ok = manager_->setReceiveDir(path, error);
            CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
            reply->SetBool("success", ok);
            reply->SetString("receiveDir", manager_->receiveDir().generic_string());
            reply->SetString("error", error);
            callback->Success(cefWriteJson(reply));
            return;
        }
        if (method == "pick_files" || method == "pick_folder") {
            const auto picked = method == "pick_files"
                ? deunic::platform::pickFiles()
                : deunic::platform::pickFolder();
            CefRefPtr<CefListValue> paths = CefListValue::Create();
            size_t index = 0;
            for (const auto& item : picked) {
                CefRefPtr<CefDictionaryValue> entry = CefDictionaryValue::Create();
                entry->SetString("path", item.path.generic_string());
                entry->SetString("name", item.name);
                entry->SetDouble("size", static_cast<double>(item.size));
                entry->SetString("kind", item.directory ? "folder" : "file");
                paths->SetDictionary(index++, entry);
            }
            CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
            reply->SetList("paths", paths);
            callback->Success(cefWriteJson(reply));
            return;
        }
        callback->Failure(-2, "Unknown sharing method");
    }

    deunic::DeUnicCore& core_;
    deunic::LanDiscovery* discovery_;
    deunic::TransferManager* manager_;
    DeUnicSharingStatePtr state_;
    const std::string appUrl_;
    CefRefPtr<CefMessageRouterBrowserSide> router_;
    size_t browserCount_ = 0;
    IMPLEMENT_REFCOUNTING(Client);
};

DeUnicCefApp::~DeUnicCefApp() = default;

namespace {
class MainWindowDelegate final : public CefWindowDelegate {
public:
    explicit MainWindowDelegate(CefRefPtr<CefBrowserView> browserView)
        : browserView_(std::move(browserView)) {}

    void OnWindowCreated(CefRefPtr<CefWindow> window) override {
        window->SetBackgroundColor(kAppBackgroundColor);
        window->AddChildView(browserView_);
        window->SetToFillLayout();
        window->SetTitle("DeUnic");
#if defined(__linux__)
        applyWindowIcon(window);
#elif defined(_WIN32)
        if (const HWND hwnd = window->GetWindowHandle()) {
            if (const HICON icon =
                    LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101)))
                SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        }
#endif
        window->Show();
    }
    void OnWindowBoundsChanged(CefRefPtr<CefWindow>,
                               const CefRect&) override {
        if (CefRefPtr<CefBrowser> browser = browserView_->GetBrowser())
            browser->GetHost()->NotifyMoveOrResizeStarted();
    }
    cef_runtime_style_t GetWindowRuntimeStyle() override {
        return CEF_RUNTIME_STYLE_ALLOY;
    }
    CefRect GetInitialBounds(CefRefPtr<CefWindow>) override {
        return CefRect(0, 0, 1100, 760);
    }

private:
    CefRefPtr<CefBrowserView> browserView_;
    IMPLEMENT_REFCOUNTING(MainWindowDelegate);
};

class BrowserViewDelegate final : public CefBrowserViewDelegate {
public:
    cef_runtime_style_t GetBrowserRuntimeStyle() override {
        return CEF_RUNTIME_STYLE_ALLOY;
    }

private:
    IMPLEMENT_REFCOUNTING(BrowserViewDelegate);
};
} // namespace

DeUnicCefApp::DeUnicCefApp(std::filesystem::path uiIndex)
    : uiIndex_(std::move(uiIndex)) {}

void DeUnicCefApp::SetCore(deunic::DeUnicCore& core) {
    core_ = &core;
}

void DeUnicCefApp::SetSharing(deunic::LanDiscovery& discovery,
                              deunic::TransferManager& manager,
                              DeUnicSharingStatePtr state) {
    discovery_ = &discovery;
    manager_ = &manager;
    state_ = std::move(state);
}

CefRefPtr<CefBrowserProcessHandler> DeUnicCefApp::GetBrowserProcessHandler() { return this; }
CefRefPtr<CefRenderProcessHandler> DeUnicCefApp::GetRenderProcessHandler() { return this; }

void DeUnicCefApp::OnBeforeCommandLineProcessing(
    const CefString&,
    CefRefPtr<CefCommandLine> commandLine) {
    commandLine->AppendSwitch("allow-file-access-from-files");
#if defined(__linux__)
    const auto envEquals = [](const char* name, std::string_view expected) {
        const char* value = std::getenv(name);
        return value && std::string_view(value) == expected;
    };
    // Software rendering by default on Linux: DeUnic is a static list UI, and
    // on machines whose VA-API/Vulkan driver cannot initialize (e.g. Intel
    // iHD failing and falling back to the ancient i965 driver) Chromium's
    // GPU process repeatedly aborts/restarts and burns a CPU core, which
    // looked like the app itself pegging the CPU. DEUNIC_CEF_ENABLE_GPU=1
    // opts back into hardware acceleration; DEUNIC_CEF_DISABLE_GPU=1 forces
    // software rendering even then.
    if (!envEquals("DEUNIC_CEF_ENABLE_GPU", "1") ||
        envEquals("DEUNIC_CEF_DISABLE_GPU", "1")) {
        commandLine->AppendSwitch("disable-gpu");
    }
    commandLine->AppendSwitchWithValue(
        "disable-features",
        "VaapiVideoDecoder,VaapiVideoEncoder,VaapiVideoDecodeLinuxGL,"
        "VaapiIgnoreDriverChecks");
#else
    (void)commandLine;
#endif
}

void DeUnicCefApp::OnContextInitialized() {
    CefBrowserSettings settings;
    const std::string url = makeFileUrl(uiIndex_);
    if (!core_) {
        // Throwing through CEF's C callback aborts the process; fail the
        // message loop cleanly instead (unreachable in normal startup,
        // where SetCore runs before CefInitialize).
        std::cerr << "DeUnic core must be set before CEF initialization" << std::endl;
        CefQuitMessageLoop();
        return;
    }
    client_ = new Client(*core_, discovery_, manager_, state_, url);
    auto browserView = CefBrowserView::CreateBrowserView(
        client_, url, settings, nullptr, nullptr, new BrowserViewDelegate());
    browserView->SetBackgroundColor(kAppBackgroundColor);
    CefWindow::CreateTopLevelWindow(new MainWindowDelegate(browserView));
}

void DeUnicCefApp::OnWebKitInitialized() {
    CefMessageRouterConfig config;
    rendererRouter_ = CefMessageRouterRendererSide::Create(config);
}

void DeUnicCefApp::OnContextCreated(CefRefPtr<CefBrowser> browser,
                                    CefRefPtr<CefFrame> frame,
                                    CefRefPtr<CefV8Context> context) {
    rendererRouter_->OnContextCreated(browser, frame, context);
}

bool DeUnicCefApp::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                            CefRefPtr<CefFrame> frame,
                                            CefProcessId source,
                                            CefRefPtr<CefProcessMessage> message) {
    return rendererRouter_->OnProcessMessageReceived(browser, frame, source, message);
}

int RunDeUnicCef(CefMainArgs& args, const std::filesystem::path& dataDirectory) {
    const std::filesystem::path uiIndex =
#ifdef UNIC_UI_INDEX
        UNIC_UI_INDEX;
#else
        std::filesystem::current_path() / "ui" / "dist" / "index.html";
#endif
    CefRefPtr<DeUnicCefApp> app = new DeUnicCefApp(uiIndex);

#if defined(__linux__)
    const bool utilityProcess = isUtilityProcess(args);
#else
    constexpr bool utilityProcess = false;
#endif
    CefRefPtr<CefApp> subprocessApp;
    if (!utilityProcess)
        subprocessApp = app;

    const int subprocessExit = CefExecuteProcess(args, subprocessApp, nullptr);
    if (subprocessExit >= 0) return subprocessExit;

    const auto absoluteDataDirectory = std::filesystem::absolute(dataDirectory);
    std::filesystem::create_directories(absoluteDataDirectory);
#if !defined(_WIN32)
    std::filesystem::permissions(
        absoluteDataDirectory,
        std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace
    );
#endif
    deunic::DesktopUserRepository repository(absoluteDataDirectory / "users.sqlite3");
    deunic::DesktopPasswordHasher hasher;
    deunic::DeUnicCore core(repository, hasher);

    auto state = std::make_shared<DeUnicSharingState>();
    const std::string platformName =
#if defined(_WIN32)
        "Windows";
#else
        "Linux";
#endif
    const std::string displayName = deviceDisplayName();

    deunic::TransferManager::Config sharingConfig;
    sharingConfig.dataDir = absoluteDataDirectory;
    sharingConfig.deviceName = displayName;
    sharingConfig.platform = platformName;
    sharingConfig.receiveDir = homeDirectory() / "Downloads" / "DeUnic";
    std::filesystem::create_directories(sharingConfig.receiveDir);
    sharingConfig.listenPort = 47778;

    deunic::TransferManager manager(sharingConfig);
    deunic::LanDiscovery discovery;
    discovery.setOnDevicesChanged([state] {
        DeUnicPushSharingEvent(state, "{\"kind\":\"devices_changed\"}");
    });
    manager.setDeviceResolver([&discovery](const std::string& deviceId) {
        return discovery.findDevice(deviceId);
    });
    if (!manager.start([state](const deunic::TransferEvent& event) {
            DeUnicPushSharingEvent(state, deunic::transferEventJson(event));
        })) {
        std::cerr << "Could not start the local file-transfer listener on port 47778"
                  << std::endl;
        return 1;
    }
    if (const char* allowTest = std::getenv("DEUNIC_ALLOW_TEST_PEERS");
        allowTest && std::string_view(allowTest) == "1")
        discovery.setAcceptTestPeers(true);
    discovery.start(manager.identity().deviceId, displayName, platformName, 47778,
                    manager.identity().fingerprint);

    app->SetCore(core);
    app->SetSharing(discovery, manager, state);

    CefSettings settings;
    settings.no_sandbox = true;
    const auto cacheDirectory = absoluteDataDirectory / "cef";
    std::filesystem::create_directories(cacheDirectory);
    CefString(&settings.root_cache_path) = cacheDirectory.string();
    CefString(&settings.cache_path) = (cacheDirectory / "default").string();
    CefString(&settings.resources_dir_path) = UNIC_CEF_RESOURCES_DIR;
    CefString(&settings.locales_dir_path) =
        (std::filesystem::path(UNIC_CEF_RESOURCES_DIR) / "locales").string();
    if (!CefInitialize(args, settings, app, nullptr)) {
        std::cerr << "CEF initialization failed" << std::endl;
        discovery.stop();
        manager.stop();
        return 1;
    }
    CefRunMessageLoop();
    // Stop the LAN services before CefShutdown: their workers post events
    // to CEF's UI thread, and posting after shutdown is use-after-free.
    // Their destructors also stop them, but only after CEF is gone.
    discovery.stop();
    manager.stop();
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->browser = nullptr;
        state->pendingEvents.clear();
    }
    CefShutdown();
    return 0;
}

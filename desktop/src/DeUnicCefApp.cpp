#include "DeUnicCefApp.h"

#include "DesktopStorage.h"
#include "cef_browser.h"
#include "cef_browser_view.h"
#include "cef_command_line.h"
#include "cef_display_handler.h"
#include "cef_fill_layout.h"
#include "cef_load_handler.h"
#include "cef_parser.h"
#include "cef_request_handler.h"
#include "cef_values.h"
#include "cef_window.h"

#include <cstdlib>
#include <cctype>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

constexpr cef_color_t kAppBackgroundColor = CefColorSetARGB(255, 247, 248, 252);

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
#endif

} // namespace

namespace {

class CompleteAuthTask final : public CefTask {
public:
    CompleteAuthTask(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback,
                     deunic::AuthReply result)
        : callback_(std::move(callback)), result_(std::move(result)) {}
    void Execute() override {
        CefRefPtr<CefDictionaryValue> reply = CefDictionaryValue::Create();
        reply->SetBool("success", result_.success);
        reply->SetString("message", result_.message);
        CefRefPtr<CefValue> replyValue = CefValue::Create();
        replyValue->SetDictionary(reply);
        callback_->Success(CefWriteJSON(replyValue, JSON_WRITER_DEFAULT));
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

} // namespace

class DeUnicCefApp::Client final : public CefClient,
                                   public CefLifeSpanHandler,
                                   public CefLoadHandler,
                                   public CefDisplayHandler,
                                   public CefRequestHandler,
                                   public CefMessageRouterBrowserSide::Handler {
public:
    Client(deunic::DeUnicCore& core, std::string appUrl)
        : core_(core), appUrl_(std::move(appUrl)) {
        CefMessageRouterConfig config;
        router_ = CefMessageRouterBrowserSide::Create(config);
        router_->AddHandler(this, false);
    }
    ~Client() override { router_->RemoveHandler(this); }
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
    void OnAfterCreated(CefRefPtr<CefBrowser>) override { ++browserCount_; }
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
    deunic::DeUnicCore& core_;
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

CefRefPtr<CefBrowserProcessHandler> DeUnicCefApp::GetBrowserProcessHandler() { return this; }
CefRefPtr<CefRenderProcessHandler> DeUnicCefApp::GetRenderProcessHandler() { return this; }

void DeUnicCefApp::OnBeforeCommandLineProcessing(
    const CefString&,
    CefRefPtr<CefCommandLine> commandLine) {
    commandLine->AppendSwitch("allow-file-access-from-files");
#if defined(__linux__)
    if (const char* disableGpu = std::getenv("DEUNIC_CEF_DISABLE_GPU");
        disableGpu && std::string_view(disableGpu) == "1") {
        commandLine->AppendSwitch("disable-gpu");
    }
    commandLine->AppendSwitchWithValue(
        "disable-features", "VaapiVideoDecoder,VaapiVideoEncoder");
#else
    (void)commandLine;
#endif
}

void DeUnicCefApp::OnContextInitialized() {
    CefBrowserSettings settings;
    const std::string url = makeFileUrl(uiIndex_);
    if (!core_)
        throw std::logic_error("DeUnic core must be set before CEF initialization");
    client_ = new Client(*core_, url);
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
    app->SetCore(core);

    CefSettings settings;
    settings.no_sandbox = true;
    const auto cacheDirectory = absoluteDataDirectory / "cef";
    std::filesystem::create_directories(cacheDirectory);
    CefString(&settings.root_cache_path) = cacheDirectory.string();
    CefString(&settings.cache_path) = (cacheDirectory / "default").string();
    CefString(&settings.resources_dir_path) = UNIC_CEF_RESOURCES_DIR;
    CefString(&settings.locales_dir_path) =
        (std::filesystem::path(UNIC_CEF_RESOURCES_DIR) / "locales").string();
    if (!CefInitialize(args, settings, app, nullptr))
        throw std::runtime_error("CEF initialization failed");
    CefRunMessageLoop();
    CefShutdown();
    return 0;
}

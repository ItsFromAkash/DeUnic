#pragma once

#include "DeUnicCore.h"
#include "DeUnicSharing.h"
#include "DeUnicTransfer.h"
#include "cef_app.h"
#include "cef_browser.h"
#include "cef_message_router.h"

#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

struct DeUnicSharingState {
    std::mutex mutex;
    std::vector<std::string> pendingEvents;
    CefRefPtr<CefBrowser> browser;
    std::map<std::string, deunic::SharingDevice> manualPeers;
};

using DeUnicSharingStatePtr = std::shared_ptr<DeUnicSharingState>;

void DeUnicPushSharingEvent(const DeUnicSharingStatePtr& state, const std::string& eventJson);

class DeUnicCefApp final : public CefApp,
                           public CefBrowserProcessHandler,
                           public CefRenderProcessHandler {
public:
    explicit DeUnicCefApp(std::filesystem::path uiIndex);
    ~DeUnicCefApp() override;
    void SetCore(deunic::DeUnicCore& core);
    void SetSharing(deunic::LanDiscovery& discovery,
                    deunic::TransferManager& manager,
                    DeUnicSharingStatePtr state);
    CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override;
    CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override;
    void OnBeforeCommandLineProcessing(
        const CefString& processType,
        CefRefPtr<CefCommandLine> commandLine) override;
    void OnContextInitialized() override;
    void OnWebKitInitialized() override;
    void OnContextCreated(CefRefPtr<CefBrowser> browser,
                          CefRefPtr<CefFrame> frame,
                          CefRefPtr<CefV8Context> context) override;
    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  CefProcessId sourceProcess,
                                  CefRefPtr<CefProcessMessage> message) override;

private:
    class Client;
    deunic::DeUnicCore* core_ = nullptr;
    deunic::LanDiscovery* discovery_ = nullptr;
    deunic::TransferManager* manager_ = nullptr;
    DeUnicSharingStatePtr state_;
    std::filesystem::path uiIndex_;
    CefRefPtr<Client> client_;
    CefRefPtr<CefMessageRouterRendererSide> rendererRouter_;
    IMPLEMENT_REFCOUNTING(DeUnicCefApp);
};

int RunDeUnicCef(CefMainArgs& args, const std::filesystem::path& dataDirectory);

package com.deunic.app;

import android.app.Activity;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import android.webkit.JavascriptInterface;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.File;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.io.InputStream;

public final class MainActivity extends Activity {
    private static final String NATIVE_ERROR_REPLY =
        "{\"success\":false,\"message\":\"Native service error.\"}";
    private static final String LOCAL_ASSET_HOST = "appassets.androidplatform.net";
    private WebView webView;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        webView = new WebView(this);
        setContentView(webView);

        WebSettings settings = webView.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(false);
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setAllowFileAccessFromFileURLs(false);
        settings.setAllowUniversalAccessFromFileURLs(false);
        webView.setWebViewClient(new LocalAssetClient());
        webView.addJavascriptInterface(new NativeBridge(), "DeUnic");
        webView.loadUrl("https://appassets.androidplatform.net/frontend/index.html");
    }

    private final class NativeBridge {
        @JavascriptInterface
        public void postMessage(String requestJson) {
            String requestId = null;
            try {
                JSONObject request = new JSONObject(requestJson);
                requestId = request.getString("id");
                File database = new File(getFilesDir(), "users.sqlite3");
                String reply = DeUnicNative.authenticate(
                    database.getAbsolutePath(),
                    request.getString("method"),
                    request.getString("email"),
                    request.getString("password")
                );
                resolveRequest(requestId, reply);
            } catch (JSONException | RuntimeException error) {
                Log.e("DeUnic", "Native authentication request failed", error);
                if (requestId != null && !requestId.isEmpty()) {
                    resolveRequest(requestId, NATIVE_ERROR_REPLY);
                }
            }
        }
    }

    private void resolveRequest(String requestId, String replyJson) {
        String response;
        try {
            response = new JSONObject(replyJson).toString();
        } catch (JSONException error) {
            Log.e("DeUnic", "Native authentication returned invalid JSON", error);
            response = NATIVE_ERROR_REPLY;
        }
        String script = "window.__deunicResolve(" + JSONObject.quote(requestId) +
            "," + response + ");";
        webView.post(() -> webView.evaluateJavascript(script, null));
    }

    private final class LocalAssetClient extends WebViewClient {
        @Override
        public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
            return !isLocalAsset(request.getUrl());
        }

        @Override
        public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request) {
            Uri uri = request.getUrl();
            if (!isLocalAsset(uri)) {
                return super.shouldInterceptRequest(view, request);
            }
            String path = uri.getPath();
            if (path == null || path.isEmpty() || "/".equals(path)) path = "/frontend/index.html";
            else if (path.startsWith("/")) path = path.substring(1);
            try {
                InputStream stream = getAssets().open(path);
                String mime = path.endsWith(".js") ? "text/javascript"
                    : path.endsWith(".css") ? "text/css"
                    : path.endsWith(".svg") ? "image/svg+xml"
                    : path.endsWith(".html") ? "text/html"
                    : path.endsWith(".woff2") ? "font/woff2"
                    : "application/octet-stream";
                return new WebResourceResponse(mime, "UTF-8", stream);
            } catch (IOException error) {
                return new WebResourceResponse("text/plain", "UTF-8", 404,
                    "Not found", null, new ByteArrayInputStream(new byte[0]));
            }
        }
    }

    private static boolean isLocalAsset(Uri uri) {
        return "https".equals(uri.getScheme()) &&
            LOCAL_ASSET_HOST.equalsIgnoreCase(uri.getHost()) &&
            uri.getPort() == -1 && uri.getUserInfo() == null;
    }
}

package com.deunic.app

import android.app.Activity
import android.net.Uri
import android.os.Bundle
import android.util.Log
import android.webkit.JavascriptInterface
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebSettings
import android.webkit.WebView
import android.webkit.WebViewClient
import org.json.JSONException
import org.json.JSONObject
import java.io.ByteArrayInputStream
import java.io.File
import java.io.IOException
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors

class MainActivity : Activity() {
    private lateinit var webView: WebView
    private val nativeExecutor: ExecutorService = Executors.newSingleThreadExecutor()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        webView = WebView(this)
        setContentView(webView)

        val settings: WebSettings = webView.settings
        settings.javaScriptEnabled = true
        settings.domStorageEnabled = false
        settings.allowFileAccess = false
        settings.allowContentAccess = false
        settings.allowFileAccessFromFileURLs = false
        settings.allowUniversalAccessFromFileURLs = false
        webView.webViewClient = LocalAssetClient()
        webView.addJavascriptInterface(NativeBridge(), "DeUnic")
        webView.loadUrl("https://appassets.androidplatform.net/frontend/index.html")
    }

    private inner class NativeBridge {
        @JavascriptInterface
        fun postMessage(requestJson: String) {
            nativeExecutor.execute {
                var requestId: String? = null
                try {
                    val request = JSONObject(requestJson)
                    requestId = request.getString("id")
                    val method = request.getString("method")
                    val email = request.getString("email")
                    val password = request.getString("password")
                    if ((method != "login" && method != "register") ||
                        email.length > 254 ||
                        password.length > 1024
                    ) {
                        resolveRequest(requestId, NATIVE_ERROR_REPLY)
                        return@execute
                    }
                    val database = File(filesDir, "users.sqlite3")
                    val reply = DeUnicNative.authenticate(
                        database.absolutePath,
                        method,
                        email,
                        password
                    )
                    resolveRequest(requestId, reply)
                } catch (error: JSONException) {
                    handleNativeRequestFailure(error, requestId)
                } catch (error: RuntimeException) {
                    handleNativeRequestFailure(error, requestId)
                }
            }
        }
    }

    override fun onDestroy() {
        nativeExecutor.shutdown()
        super.onDestroy()
    }

    private fun handleNativeRequestFailure(error: Exception, requestId: String?) {
        Log.e("DeUnic", "Native authentication request failed", error)
        if (!requestId.isNullOrEmpty()) {
            resolveRequest(requestId, NATIVE_ERROR_REPLY)
        }
    }

    private fun resolveRequest(requestId: String, replyJson: String) {
        val response = try {
            JSONObject(replyJson).toString()
        } catch (error: JSONException) {
            Log.e("DeUnic", "Native authentication returned invalid JSON", error)
            NATIVE_ERROR_REPLY
        }
        val script = "window.__deunicResolve(${JSONObject.quote(requestId)},$response);"
        webView.post { webView.evaluateJavascript(script, null) }
    }

    private inner class LocalAssetClient : WebViewClient() {
        override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean =
            !isLocalAsset(request.url)

        override fun shouldInterceptRequest(
            view: WebView,
            request: WebResourceRequest
        ): WebResourceResponse? {
            val uri = request.url
            if (!isLocalAsset(uri)) {
                return super.shouldInterceptRequest(view, request)
            }
            var path = uri.path
            if (path.isNullOrEmpty() || path == "/") {
                path = "/frontend/index.html"
            } else if (path.startsWith("/")) {
                path = path.substring(1)
            }
            return try {
                val stream = assets.open(path)
                val mime = when {
                    path.endsWith(".js") -> "text/javascript"
                    path.endsWith(".css") -> "text/css"
                    path.endsWith(".svg") -> "image/svg+xml"
                    path.endsWith(".html") -> "text/html"
                    path.endsWith(".woff2") -> "font/woff2"
                    else -> "application/octet-stream"
                }
                WebResourceResponse(mime, "UTF-8", stream)
            } catch (error: IOException) {
                WebResourceResponse(
                    "text/plain",
                    "UTF-8",
                    404,
                    "Not found",
                    null,
                    ByteArrayInputStream(byteArrayOf())
                )
            }
        }
    }

    private companion object {
        const val NATIVE_ERROR_REPLY =
            "{\"success\":false,\"message\":\"Native service error.\"}"
        const val LOCAL_ASSET_HOST = "appassets.androidplatform.net"

        fun isLocalAsset(uri: Uri): Boolean =
            uri.scheme == "https" &&
                LOCAL_ASSET_HOST.equals(uri.host, ignoreCase = true) &&
                uri.port == -1 &&
                uri.userInfo == null
    }
}

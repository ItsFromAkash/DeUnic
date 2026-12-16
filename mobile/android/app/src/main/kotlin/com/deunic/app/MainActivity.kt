package com.deunic.app

import android.Manifest
import android.app.Activity
import android.content.BroadcastReceiver
import android.content.Context
import android.content.ContentValues
import android.content.Intent
import android.content.IntentFilter
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.media.MediaMetadataRetriever
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.content.pm.PackageManager
import android.provider.DocumentsContract
import android.provider.MediaStore
import android.provider.OpenableColumns
import android.util.Base64
import android.util.Log
import android.webkit.JavascriptInterface
import android.webkit.MimeTypeMap
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebSettings
import android.webkit.WebView
import android.webkit.WebViewClient
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.FileInputStream
import java.io.FilterInputStream
import java.io.FileOutputStream
import java.io.IOException
import java.util.UUID
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors

class MainActivity : Activity() {
    private lateinit var webView: WebView
    private val nativeExecutor: ExecutorService = Executors.newSingleThreadExecutor()
    private val sharingExecutor: ExecutorService = Executors.newCachedThreadPool()
    private var eventReceiverRegistered = false
    private val transferEventReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context?, intent: Intent?) {
            intent?.getStringExtra(TransferForegroundService.EXTRA_EVENT_JSON)?.let(::onNativeEvent)
        }
    }

    private var pendingPickRequestId: String? = null
    private var pendingPickFolder = false
    private var pickedDir: File? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        webView = WebView(this)
        webView.setBackgroundColor(0xFF0A0A0A.toInt())
        webView.overScrollMode = WebView.OVER_SCROLL_NEVER
        webView.isVerticalScrollBarEnabled = false
        webView.isHorizontalScrollBarEnabled = false
        setContentView(webView)

        startTransferService()
        requestNotificationPermissionIfNeeded()

        val settings: WebSettings = webView.settings
        settings.javaScriptEnabled = true
        settings.domStorageEnabled = true
        settings.allowFileAccess = false
        settings.allowContentAccess = false
        settings.allowFileAccessFromFileURLs = false
        settings.allowUniversalAccessFromFileURLs = false
        webView.webViewClient = LocalAssetClient()
        webView.addJavascriptInterface(NativeBridge(), "DeUnic")
        webView.loadUrl("https://appassets.androidplatform.net/frontend/index.html")
    }

    // Called from native threads via JNI when sharing events occur.
    fun onNativeEvent(eventJson: String) {
        webView.post {
            webView.evaluateJavascript("window.__deunicNativeEvent($eventJson);", null)
        }
    }

    override fun onStart() {
        super.onStart()
        val filter = IntentFilter(TransferForegroundService.ACTION_NATIVE_EVENT)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            registerReceiver(transferEventReceiver, filter, Context.RECEIVER_NOT_EXPORTED)
        } else {
            @Suppress("DEPRECATION")
            registerReceiver(transferEventReceiver, filter)
        }
        eventReceiverRegistered = true
    }

    override fun onResume() {
        super.onResume()
        webView.postDelayed({
            webView.evaluateJavascript(
                "window.dispatchEvent(new Event('deunic:refresh'));",
                null
            )
        }, 250)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        dispatchNotificationRoute(intent)
    }

    override fun onStop() {
        if (eventReceiverRegistered) {
            unregisterReceiver(transferEventReceiver)
            eventReceiverRegistered = false
        }
        super.onStop()
    }

    override fun onDestroy() {
        nativeExecutor.shutdown()
        sharingExecutor.shutdown()
        super.onDestroy()
    }

    private fun startTransferService() {
        try {
            val service = Intent(this, TransferForegroundService::class.java)
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                startForegroundService(service)
            } else {
                startService(service)
            }
        } catch (error: RuntimeException) {
            Log.e("DeUnic", "Could not start background transfer service", error)
        }
    }

    private fun requestNotificationPermissionIfNeeded() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
        ) {
            requestPermissions(arrayOf(Manifest.permission.POST_NOTIFICATIONS), REQUEST_NOTIFICATIONS)
        }
    }

    private fun dispatchNotificationRoute(intent: Intent?) {
        val view = intent?.getStringExtra(TransferForegroundService.EXTRA_OPEN_VIEW) ?: return
        val safeView = if (view == "receive" || view == "transfers" || view == "gallery") view else "devices"
        webView.post {
            webView.evaluateJavascript(
                "window.dispatchEvent(new CustomEvent('deunic:navigate',{detail:${JSONObject.quote(safeView)}}));",
                null
            )
        }
    }

    // ---- sharing dispatch ----

    private fun receiveDir(): File =
        getExternalFilesDir("DeUnic") ?: File(filesDir, "received")

    private fun deviceDisplayName(): String {
        val parts = listOf(Build.MANUFACTURER, Build.MODEL).filter { !it.isNullOrBlank() }
        return if (parts.isEmpty()) "DeUnic Android" else parts.joinToString(" ")
    }

    private fun handleSharing(requestId: String?, method: String, request: JSONObject) {
        try {
            val reply: String = when (method) {
                "sharing_start" -> DeUnicNative.startSharing(
                    filesDir.absolutePath,
                    receiveDir().absolutePath,
                    deviceDisplayName(),
                    "Android"
                )
                "sharing_devices" -> DeUnicNative.listDevices()
                "sharing_send" -> {
                    val paths = request.optJSONArray("paths") ?: JSONArray()
                    val deviceIds = request.optJSONArray("deviceIds") ?: JSONArray()
                    DeUnicNative.sendFiles(stringArray(paths), stringArray(deviceIds))
                }
                "sharing_cancel" -> boolReply(
                    DeUnicNative.cancelTransfer(request.optString("transferId"))
                )
                "sharing_retry" -> boolReply(
                    DeUnicNative.retryTransfer(request.optString("transferId"))
                )
                "sharing_dismiss" -> boolReply(
                    DeUnicNative.dismissTransfer(request.optString("transferId"))
                )
                "sharing_clear_finished" ->
                    "{\"success\":true,\"removed\":${DeUnicNative.clearFinishedTransfers()}}"
                "sharing_transfers" -> DeUnicNative.listTransfers()
                "sharing_incoming" -> DeUnicNative.listIncoming()
                "respond_incoming" -> {
                    DeUnicNative.respondIncoming(
                        request.optString("incomingId"),
                        request.optBoolean("accept")
                    )
                    boolReply(true)
                }
                "sharing_pair" -> boolReply(
                    DeUnicNative.requestPairing(request.optString("deviceId"))
                )
                "respond_pairing" -> {
                    DeUnicNative.respondPairing(
                        request.optString("incomingId"),
                        request.optBoolean("accept")
                    )
                    boolReply(true)
                }
                "sharing_unpair" -> boolReply(
                    DeUnicNative.unpair(request.optString("deviceId"))
                )
                "sharing_set_receive_dir" ->
                    "{\"success\":false,\"error\":\"Download location can be changed on desktop.\"}"
                "gallery_list" -> galleryListJson()
                "gallery_save" -> gallerySaveJson(request.optJSONArray("paths") ?: JSONArray())
                "gallery_delete" -> galleryDeleteJson(request.optJSONArray("paths") ?: JSONArray())
                "gallery_read_text" -> galleryReadTextJson(request.optString("path"))
                else -> NATIVE_ERROR_REPLY
            }
            if (requestId != null) resolveRequest(requestId, reply)
        } catch (error: Exception) {
            Log.e("DeUnic", "Sharing request failed", error)
            if (requestId != null) resolveRequest(requestId, NATIVE_ERROR_REPLY)
        }
    }

    private fun stringArray(json: JSONArray): Array<String> {
        val result = ArrayList<String>()
        for (i in 0 until json.length()) result.add(json.optString(i))
        return result.toTypedArray()
    }

    private fun boolReply(ok: Boolean): String = "{\"success\":$ok}"

    // ---- gallery (downloaded files) ----

    private fun resolveGalleryFile(relativePath: String): File? {
        if (relativePath.isBlank()) return null
        val root = receiveDir().canonicalFile
        val file = File(root, relativePath).canonicalFile
        val rootPath = root.path
        if (file.path != rootPath && !file.path.startsWith(rootPath + File.separator)) return null
        return if (file.isFile) file else null
    }

    private fun galleryMime(file: File): String {
        val ext = file.name.substringAfterLast('.', "").lowercase()
        val mime = MimeTypeMap.getSingleton().getMimeTypeFromExtension(ext)
        if (!mime.isNullOrEmpty()) return mime
        return when (ext) {
            "txt" -> "text/plain"
            "md" -> "text/markdown"
            "csv" -> "text/csv"
            else -> ""
        }
    }

    private fun galleryCategory(file: File): String {
        val ext = file.name.substringAfterLast('.', "").lowercase()
        val mime = galleryMime(file)
        return when {
            mime.startsWith("image/") -> "image"
            mime.startsWith("video/") -> "video"
            ext in GALLERY_DOCUMENT_EXTENSIONS || mime.startsWith("text/") -> "document"
            else -> "other"
        }
    }

    private fun bitmapToJpegDataUrl(bitmap: Bitmap): String? {
        val out = ByteArrayOutputStream()
        val ok = bitmap.compress(Bitmap.CompressFormat.JPEG, 72, out)
        bitmap.recycle()
        if (!ok) return null
        return "data:image/jpeg;base64," + Base64.encodeToString(out.toByteArray(), Base64.NO_WRAP)
    }

    private fun scaledBitmap(source: Bitmap, maxDimension: Int = 360): Bitmap {
        if (source.width <= maxDimension && source.height <= maxDimension) return source
        val ratio = minOf(
            maxDimension.toFloat() / source.width,
            maxDimension.toFloat() / source.height
        )
        return Bitmap.createScaledBitmap(
            source,
            maxOf(1, (source.width * ratio).toInt()),
            maxOf(1, (source.height * ratio).toInt()),
            true
        )
    }

    private fun imageThumbnailDataUrl(file: File): String? {
        return try {
            val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
            BitmapFactory.decodeFile(file.absolutePath, bounds)
            if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null
            var sample = 1
            var w = bounds.outWidth
            var h = bounds.outHeight
            while (w / 2 >= 360 && h / 2 >= 360) {
                w /= 2
                h /= 2
                sample *= 2
            }
            val options = BitmapFactory.Options().apply { inSampleSize = sample }
            val decoded = BitmapFactory.decodeFile(file.absolutePath, options) ?: return null
            val scaled = scaledBitmap(decoded)
            if (scaled !== decoded) decoded.recycle()
            bitmapToJpegDataUrl(scaled)
        } catch (error: Throwable) {
            null
        }
    }

    private fun videoThumbnailDataUrl(file: File): String? {
        var retriever: MediaMetadataRetriever? = null
        return try {
            val created = MediaMetadataRetriever()
            retriever = created
            created.setDataSource(file.absolutePath)
            var frame = created.getFrameAtTime(0, MediaMetadataRetriever.OPTION_CLOSEST_SYNC)
            if (frame == null) {
                frame = created.getFrameAtTime(0, MediaMetadataRetriever.OPTION_CLOSEST)
            }
            if (frame == null) {
                val durationMs = created.extractMetadata(
                    MediaMetadataRetriever.METADATA_KEY_DURATION
                )?.toLongOrNull() ?: 0L
                val midMicros = if (durationMs > 0) (durationMs / 2) * 1000 else 500_000L
                frame = created.getFrameAtTime(midMicros, MediaMetadataRetriever.OPTION_CLOSEST_SYNC)
                    ?: created.getFrameAtTime(midMicros, MediaMetadataRetriever.OPTION_CLOSEST)
            }
            if (frame == null) {
                Log.w("DeUnic", "No video frame available for thumbnail: ${file.name}")
                return null
            }
            val scaled = scaledBitmap(frame)
            if (scaled !== frame) frame.recycle()
            bitmapToJpegDataUrl(scaled)
        } catch (error: Throwable) {
            Log.w("DeUnic", "Video thumbnail failed for ${file.name}: $error")
            null
        } finally {
            try {
                retriever?.release()
            } catch (error: RuntimeException) {
                // Nothing useful to do while releasing a thumbnail retriever.
            }
        }
    }

    private fun galleryListJson(): String {
        val root = receiveDir()
        val files = ArrayList<File>()
        if (root.isDirectory) {
            root.walkTopDown().forEach { candidate ->
                if (candidate.isFile &&
                    !candidate.name.endsWith(".part") &&
                    !candidate.name.startsWith(".deunic")
                ) {
                    files.add(candidate)
                }
            }
        }
        files.sortByDescending { it.lastModified() }
        val items = JSONArray()
        var thumbBudget = 150
        for (file in files.take(400)) {
            val category = galleryCategory(file)
            var thumb: String? = null
            if (thumbBudget > 0 && (category == "image" || category == "video")) {
                thumbBudget--
                thumb = if (category == "image") {
                    imageThumbnailDataUrl(file)
                } else {
                    videoThumbnailDataUrl(file)
                }
            }
            val item = JSONObject()
            item.put("name", file.name)
            item.put("path", file.relativeTo(root).path.replace(File.separatorChar, '/'))
            item.put("category", category)
            item.put("size", file.length())
            item.put("modified", file.lastModified())
            item.put("mime", galleryMime(file))
            item.put("thumb", thumb ?: JSONObject.NULL)
            items.put(item)
        }
        return JSONObject().put("success", true).put("files", items).toString()
    }

    private fun galleryReadTextJson(relativePath: String): String {
        val file = resolveGalleryFile(relativePath)
            ?: return JSONObject().put("success", false).put("error", "File not found.").toString()
        val cap = 512 * 1024
        val truncated = file.length() > cap
        val bytes = try {
            FileInputStream(file).use { input ->
                val buffer = ByteArrayOutputStream()
                val chunk = ByteArray(64 * 1024)
                var remaining = cap
                while (remaining > 0) {
                    val read = input.read(chunk, 0, minOf(chunk.size, remaining))
                    if (read < 0) break
                    buffer.write(chunk, 0, read)
                    remaining -= read
                }
                buffer.toByteArray()
            }
        } catch (error: Exception) {
            return JSONObject().put("success", false).put("error", "Could not read the file.").toString()
        }
        return JSONObject()
            .put("success", true)
            .put("text", String(bytes, Charsets.UTF_8))
            .put("truncated", truncated)
            .toString()
    }

    private fun mediaCollectionFor(category: String): Uri = when (category) {
        "image" -> MediaStore.Images.Media.EXTERNAL_CONTENT_URI
        "video" -> MediaStore.Video.Media.EXTERNAL_CONTENT_URI
        else -> MediaStore.Downloads.EXTERNAL_CONTENT_URI
    }

    private fun mediaQueryExists(
        category: String,
        selection: String,
        args: Array<String>
    ): Boolean {
        return try {
            contentResolver.query(
                mediaCollectionFor(category),
                arrayOf(MediaStore.MediaColumns._ID),
                selection,
                args,
                null
            )?.use { cursor -> cursor.moveToFirst() } ?: false
        } catch (error: Exception) {
            false
        }
    }

    private fun saveGalleryFile(file: File): Pair<String, String> {
        val category = galleryCategory(file)
        val mime = galleryMime(file).ifEmpty { "application/octet-stream" }
        val modern = Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q
        if (!modern && category != "image" && category != "video") {
            return "error" to "Saving documents to device storage requires Android 10 or newer."
        }
        val nameSelection = "${MediaStore.MediaColumns.DISPLAY_NAME}=?"
        if (mediaQueryExists(
                category,
                "$nameSelection AND ${MediaStore.MediaColumns.SIZE}=?",
                arrayOf(file.name, file.length().toString())
            )
        ) {
            return "exists" to "Already saved on this device."
        }
        var displayName = file.name
        if (mediaQueryExists(category, nameSelection, arrayOf(displayName))) {
            val dot = file.name.lastIndexOf('.')
            val stem = if (dot > 0) file.name.substring(0, dot) else file.name
            val ext = if (dot > 0) file.name.substring(dot) else ""
            var suffix = 2
            while (suffix <= 1000) {
                val candidate = "$stem ($suffix)$ext"
                if (!mediaQueryExists(category, nameSelection, arrayOf(candidate))) {
                    displayName = candidate
                    break
                }
                suffix++
            }
        }
        val values = ContentValues().apply {
            put(MediaStore.MediaColumns.DISPLAY_NAME, displayName)
            put(MediaStore.MediaColumns.MIME_TYPE, mime)
            put(MediaStore.MediaColumns.SIZE, file.length())
            if (modern) {
                put(
                    MediaStore.MediaColumns.RELATIVE_PATH,
                    when (category) {
                        "image" -> "Pictures/DeUnic"
                        "video" -> "Movies/DeUnic"
                        else -> "Download/DeUnic"
                    }
                )
                put(MediaStore.MediaColumns.IS_PENDING, 1)
            }
        }
        val uri: Uri = try {
            contentResolver.insert(mediaCollectionFor(category), values)
                ?: return "error" to "Could not create the file in device storage."
        } catch (error: SecurityException) {
            return "error" to "Storage permission is required to save files on this device."
        }
        try {
            contentResolver.openOutputStream(uri)?.use { out ->
                FileInputStream(file).use { input -> input.copyTo(out) }
            } ?: throw IOException("No output stream for saved file")
            if (modern) {
                val done = ContentValues().apply {
                    put(MediaStore.MediaColumns.IS_PENDING, 0)
                }
                contentResolver.update(uri, done, null, null)
            }
        } catch (error: Exception) {
            try {
                contentResolver.delete(uri, null, null)
            } catch (_: Exception) {
                // Best-effort cleanup of the incomplete saved copy.
            }
            throw error
        }
        return "saved" to "Saved to device storage."
    }

    private fun gallerySaveJson(paths: JSONArray): String {
        val results = JSONArray()
        for (index in 0 until paths.length()) {
            val relative = paths.optString(index)
            val result = JSONObject().put("path", relative)
            val file = resolveGalleryFile(relative)
            if (file == null) {
                result.put("status", "error").put("message", "File not found.")
                results.put(result)
                continue
            }
            try {
                val outcome = saveGalleryFile(file)
                result.put("status", outcome.first).put("message", outcome.second)
            } catch (error: Exception) {
                Log.e("DeUnic", "Gallery save failed", error)
                result.put("status", "error").put("message", "Could not save to device storage.")
            }
            results.put(result)
        }
        return JSONObject().put("success", true).put("results", results).toString()
    }

    private fun galleryDeleteJson(paths: JSONArray): String {
        val results = JSONArray()
        for (index in 0 until paths.length()) {
            val relative = paths.optString(index)
            val result = JSONObject().put("path", relative)
            if (relative.endsWith(".part", ignoreCase = true) ||
                relative.startsWith(".deunic", ignoreCase = true)
            ) {
                result.put("success", false).put("message", "This file cannot be removed.")
                results.put(result)
                continue
            }
            val file = resolveGalleryFile(relative)
            if (file == null) {
                result.put("success", false).put("message", "File not found.")
            } else {
                try {
                    val deleted = file.delete()
                    result.put("success", deleted)
                        .put("message", if (deleted) "Deleted." else "Could not delete the file.")
                } catch (error: SecurityException) {
                    Log.e("DeUnic", "Gallery delete failed", error)
                    result.put("success", false).put("message", "Permission denied.")
                }
            }
            results.put(result)
        }
        return JSONObject().put("success", true).put("results", results).toString()
    }

    private fun receivedFileResponse(
        relativePath: String,
        headers: Map<String, String>
    ): WebResourceResponse {
        val file = resolveGalleryFile(relativePath)
        if (file == null) {
            return WebResourceResponse(
                "text/plain",
                "UTF-8",
                ByteArrayInputStream(byteArrayOf())
            ).apply { setStatusCodeAndReasonPhrase(404, "Not Found") }
        }
        val ext = file.name.substringAfterLast('.', "").lowercase()
        val mime = MimeTypeMap.getSingleton().getMimeTypeFromExtension(ext)
            ?: "application/octet-stream"
        val total = file.length()
        var start = 0L
        var end = total - 1
        var partial = false
        val range = headers.entries
            .firstOrNull { it.key.equals("Range", ignoreCase = true) }?.value
        if (range != null && total > 0) {
            val match = Regex("""bytes=(\d*)-(\d*)""").find(range.trim())
            if (match != null) {
                val a = match.groupValues[1].toLongOrNull()
                val b = match.groupValues[2].toLongOrNull()
                when {
                    a != null && b != null -> {
                        start = a
                        end = minOf(b, total - 1)
                        partial = true
                    }
                    a != null -> {
                        start = a
                        partial = true
                    }
                    b != null -> {
                        start = maxOf(0L, total - b)
                        partial = true
                    }
                }
            }
        }
        if (partial && end < start) {
            start = 0L
            end = total - 1
            partial = false
        }
        if (partial && start >= total) {
            return WebResourceResponse(
                "text/plain",
                "UTF-8",
                ByteArrayInputStream(byteArrayOf())
            ).apply {
                setResponseHeaders(mapOf("Content-Range" to "bytes */$total"))
                setStatusCodeAndReasonPhrase(416, "Range Not Satisfiable")
            }
        }
        return try {
            val stream = FileInputStream(file)
            var remainingSkip = start
            while (remainingSkip > 0) {
                val skipped = stream.skip(remainingSkip)
                if (skipped <= 0L) {
                    if (stream.read() == -1) break
                    remainingSkip--
                } else {
                    remainingSkip -= skipped
                }
            }
            val length = maxOf(0L, end - start + 1)
            val bounded = object : FilterInputStream(stream) {
                private var remaining = length

                override fun read(): Int {
                    if (remaining <= 0L) return -1
                    val result = super.read()
                    if (result != -1) remaining--
                    return result
                }

                override fun read(buffer: ByteArray, offset: Int, count: Int): Int {
                    if (remaining <= 0L) return -1
                    val toRead = minOf(count.toLong(), remaining).toInt()
                    val result = super.read(buffer, offset, toRead)
                    if (result > 0) remaining -= result
                    return result
                }
            }
            val responseHeaders = mutableMapOf(
                "Accept-Ranges" to "bytes",
                "Content-Length" to length.toString()
            )
            if (partial) {
                responseHeaders["Content-Range"] = "bytes $start-$end/$total"
            }
            WebResourceResponse(mime, null, bounded).apply {
                setResponseHeaders(responseHeaders)
                if (partial) {
                    setStatusCodeAndReasonPhrase(206, "Partial Content")
                }
            }
        } catch (error: IOException) {
            WebResourceResponse(
                "text/plain",
                "UTF-8",
                ByteArrayInputStream(byteArrayOf())
            ).apply { setStatusCodeAndReasonPhrase(404, "Not Found") }
        }
    }

    // ---- native file picking (SAF) ----

    private fun launchPick(folder: Boolean, requestId: String?) {
        pendingPickRequestId = requestId
        pendingPickFolder = folder
        webView.post {
            val intent = if (folder) {
                Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).apply {
                    addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                }
            } else {
                Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                    addCategory(Intent.CATEGORY_OPENABLE)
                    type = "*/*"
                    putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true)
                    addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                }
            }
            try {
                startActivityForResult(intent, REQUEST_PICK)
            } catch (error: RuntimeException) {
                Log.e("DeUnic", "File picker failed to launch", error)
                val id = pendingPickRequestId
                pendingPickRequestId = null
                if (id != null) resolveRequest(id, "{\"paths\":[]}")
            }
        }
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != REQUEST_PICK) return
        val requestId = pendingPickRequestId
        pendingPickRequestId = null
        if (resultCode != RESULT_OK || data == null) {
            if (requestId != null) resolveRequest(requestId, "{\"paths\":[]}")
            return
        }
        val folder = pendingPickFolder
        sharingExecutor.execute {
            val reply = try {
                if (folder) copyPickedFolder(data.data) else copyPickedFiles(data)
            } catch (error: Exception) {
                Log.e("DeUnic", "Copying picked files failed", error)
                "{\"paths\":[]}"
            }
            if (requestId != null) resolveRequest(requestId, reply)
        }
    }

    private fun preparePickedDir(): File {
        pickedDir?.let { previous ->
            try {
                previous.deleteRecursively()
            } catch (error: RuntimeException) {
                Log.w("DeUnic", "Could not clean previous picked files", error)
            }
        }
        val dir = File(filesDir, "picked/${UUID.randomUUID()}")
        dir.mkdirs()
        pickedDir = dir
        return dir
    }

    private fun sanitizeName(name: String): String {
        val cleaned = name.replace('/', '_').replace('\\', '_').replace(':', '_').trim()
        return if (cleaned.isEmpty() || cleaned == "." || cleaned == "..") "item" else cleaned
    }

    private fun uniqueFile(dir: File, name: String): File {
        val base = sanitizeName(name)
        var candidate = File(dir, base)
        var suffix = 2
        while (candidate.exists()) {
            candidate = File(dir, "$base (${suffix++})")
        }
        return candidate
    }

    private fun queryColumn(uri: Uri, column: String): String? {
        return try {
            contentResolver.query(uri, arrayOf(column), null, null, null)?.use { cursor ->
                if (cursor.moveToFirst()) cursor.getString(0) else null
            }
        } catch (error: RuntimeException) {
            null
        }
    }

    private fun copyStream(source: Uri, dest: File): Long {
        val input = contentResolver.openInputStream(source)
            ?: throw IOException("Could not open $source")
        var total = 0L
        input.use { stream ->
            FileOutputStream(dest).use { output ->
                val buffer = ByteArray(256 * 1024)
                while (true) {
                    val read = stream.read(buffer)
                    if (read < 0) break
                    output.write(buffer, 0, read)
                    total += read
                }
            }
        }
        return total
    }

    private fun copyPickedFiles(data: Intent): String {
        val uris = ArrayList<Uri>()
        val clip = data.clipData
        if (clip != null) {
            for (i in 0 until clip.itemCount) uris.add(clip.getItemAt(i).uri)
        } else {
            data.data?.let { uris.add(it) }
        }
        val dir = preparePickedDir()
        val paths = JSONArray()
        for (uri in uris) {
            val displayName = queryColumn(uri, OpenableColumns.DISPLAY_NAME)
                ?: uri.lastPathSegment ?: "file"
            val dest = uniqueFile(dir, displayName)
            val size = copyStream(uri, dest)
            paths.put(
                JSONObject()
                    .put("path", dest.absolutePath)
                    .put("name", dest.name)
                    .put("size", size)
                    .put("kind", "file")
            )
        }
        return JSONObject().put("paths", paths).toString()
    }

    private fun copyTreeContents(treeUri: Uri, docId: String, destDir: File): Long {
        var total = 0L
        val childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, docId)
        val projection = arrayOf(
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE,
        )
        contentResolver.query(childrenUri, projection, null, null, null)?.use { cursor ->
            val idIndex = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_DOCUMENT_ID)
            val nameIndex = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_DISPLAY_NAME)
            val mimeIndex = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_MIME_TYPE)
            while (cursor.moveToNext()) {
                val childId = cursor.getString(idIndex) ?: continue
                val childName = cursor.getString(nameIndex) ?: "item"
                val mime = cursor.getString(mimeIndex) ?: ""
                val childUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, childId)
                if (mime == DocumentsContract.Document.MIME_TYPE_DIR) {
                    val subDir = uniqueFile(dir = destDir, name = childName)
                    if (!subDir.exists()) subDir.mkdirs()
                    total += copyTreeContents(treeUri, childId, subDir)
                } else {
                    val dest = uniqueFile(destDir, childName)
                    total += copyStream(childUri, dest)
                }
            }
        }
        return total
    }

    private fun copyPickedFolder(treeUri: Uri?): String {
        if (treeUri == null) return "{\"paths\":[]}"
        val treeId = DocumentsContract.getTreeDocumentId(treeUri)
        val rootUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, treeId)
        val rootName = queryColumn(rootUri, DocumentsContract.Document.COLUMN_DISPLAY_NAME)
            ?: "folder"
        val dir = preparePickedDir()
        val rootDir = uniqueFile(dir, rootName)
        rootDir.mkdirs()
        val size = copyTreeContents(treeUri, treeId, rootDir)
        val paths = JSONArray()
        paths.put(
            JSONObject()
                .put("path", rootDir.absolutePath)
                .put("name", rootDir.name)
                .put("size", size)
                .put("kind", "folder")
        )
        return JSONObject().put("paths", paths).toString()
    }

    // ---- JS bridge ----

    private inner class NativeBridge {
        @JavascriptInterface
        fun postMessage(requestJson: String) {
            var requestId: String? = null
            val method: String
            val request: JSONObject
            try {
                request = JSONObject(requestJson)
                requestId = request.getString("id")
                method = request.getString("method")
            } catch (error: JSONException) {
                Log.e("DeUnic", "Invalid bridge request", error)
                return
            }
            when {
                method == "pick_files" -> launchPick(false, requestId)
                method == "pick_folder" -> launchPick(true, requestId)
                method in SHARING_METHODS -> sharingExecutor.execute {
                    handleSharing(requestId, method, request)
                }
                else -> nativeExecutor.execute {
                    handleAuth(requestId, request)
                }
            }
        }
    }

    private fun handleAuth(requestId: String?, request: JSONObject) {
        try {
            val method = request.getString("method")
            val email = request.getString("email")
            val password = request.getString("password")
            if ((method != "login" && method != "register") ||
                email.length > 254 ||
                password.length > 1024
            ) {
                if (requestId != null) resolveRequest(requestId, NATIVE_ERROR_REPLY)
                return
            }
            val database = File(filesDir, "users.sqlite3")
            val reply = DeUnicNative.authenticate(
                database.absolutePath,
                method,
                email,
                password
            )
            if (requestId != null) resolveRequest(requestId, reply)
        } catch (error: Exception) {
            handleNativeRequestFailure(error, requestId)
        }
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
            Log.e("DeUnic", "Native reply returned invalid JSON", error)
            NATIVE_ERROR_REPLY
        }
        val script = "window.__deunicResolve(${JSONObject.quote(requestId)},$response);"
        webView.post { webView.evaluateJavascript(script, null) }
    }

    private inner class LocalAssetClient : WebViewClient() {
        override fun onPageFinished(view: WebView, url: String) {
            dispatchNotificationRoute(intent)
        }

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
            if (path.startsWith("received/")) {
                return receivedFileResponse(
                    path.removePrefix("received/"),
                    request.requestHeaders
                )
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
        const val REQUEST_PICK = 4777
        const val REQUEST_NOTIFICATIONS = 4778
        val GALLERY_DOCUMENT_EXTENSIONS = setOf(
            "pdf", "doc", "docx", "xls", "xlsx", "ppt", "pptx", "rtf",
            "odt", "ods", "odp", "epub", "txt", "md", "csv", "log"
        )
        const val NATIVE_ERROR_REPLY =
            "{\"success\":false,\"message\":\"Native service error.\"}"
        const val LOCAL_ASSET_HOST = "appassets.androidplatform.net"
        val SHARING_METHODS = setOf(
            "sharing_start",
            "sharing_devices",
            "sharing_send",
            "sharing_cancel",
            "sharing_retry",
            "sharing_dismiss",
            "sharing_clear_finished",
            "sharing_transfers",
            "sharing_incoming",
            "respond_incoming",
            "sharing_pair",
            "respond_pairing",
            "sharing_unpair",
            "sharing_set_receive_dir",
            "gallery_list",
            "gallery_save",
            "gallery_delete",
            "gallery_read_text"
        )

        fun isLocalAsset(uri: Uri): Boolean =
            uri.scheme == "https" &&
                LOCAL_ASSET_HOST.equals(uri.host, ignoreCase = true) &&
                uri.port == -1 &&
                uri.userInfo == null
    }
}

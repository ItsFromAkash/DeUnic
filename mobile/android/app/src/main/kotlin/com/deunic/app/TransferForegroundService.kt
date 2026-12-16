package com.deunic.app

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.ServiceInfo
import android.net.wifi.WifiManager
import android.os.Build
import android.os.IBinder
import android.util.Log
import org.json.JSONObject
import java.io.File
import java.util.concurrent.Executors

class TransferForegroundService : Service() {
    private val executor = Executors.newSingleThreadExecutor()
    private var multicastLock: WifiManager.MulticastLock? = null
    private var offerReceiverRegistered = false
    private val offerDecisionReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context?, intent: Intent?) {
            val incomingId = intent?.getStringExtra(EXTRA_INCOMING_ID) ?: return
            val accept = intent.getBooleanExtra(EXTRA_ACCEPT, false)
            executor.execute {
                try {
                    DeUnicNative.respondIncoming(incomingId, accept)
                } catch (error: Exception) {
                    Log.e("DeUnic", "Notification offer decision failed", error)
                }
            }
            try {
                notificationManager().cancel(incomingId.hashCode())
            } catch (error: RuntimeException) {
                Log.w("DeUnic", "Could not cancel transfer notification", error)
            }
        }
    }

    override fun onCreate() {
        super.onCreate()
        createChannels()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(
                SERVICE_NOTIFICATION_ID,
                serviceNotification("Ready for nearby transfers"),
                ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC
            )
        } else {
            startForeground(SERVICE_NOTIFICATION_ID, serviceNotification("Ready for nearby transfers"))
        }
        acquireMulticastLock()
        registerOfferReceiver()
        DeUnicNative.setEventBridge(this)
        executor.execute {
            try {
                val reply = JSONObject(
                    DeUnicNative.startSharing(
                        filesDir.absolutePath,
                        (getExternalFilesDir("DeUnic") ?: File(filesDir, "received")).absolutePath,
                        deviceDisplayName(),
                        "Android"
                    )
                )
                if (!reply.optBoolean("success")) {
                    Log.e("DeUnic", reply.optString("message", "Could not start sharing"))
                    updateServiceNotification("Could not start the local transfer service")
                }
            } catch (error: Exception) {
                Log.e("DeUnic", "Background sharing startup failed", error)
                updateServiceNotification("Could not start the local transfer service")
            }
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == ACTION_STOP) {
            stopSelf()
            return START_NOT_STICKY
        }
        return START_STICKY
    }

    fun onNativeEvent(eventJson: String) {
        val event = try {
            JSONObject(eventJson)
        } catch (error: Exception) {
            Log.e("DeUnic", "Native transfer event was invalid", error)
            return
        }
        when (event.optString("kind")) {
            "incoming_offer" -> {
                val offer = event.optJSONObject("offer") ?: JSONObject()
                val items = offer.optJSONArray("items")
                val firstName = items?.optJSONObject(0)?.optString("relativePath").orEmpty()
                val count = items?.length() ?: 0
                val totalBytes = offer.optLong("totalBytes")
                val incomingId = offer.optString("incomingId")
                val notification = eventNotification(
                    "File request from ${offer.optString("senderName", "Nearby device")}",
                    "$firstName${if (count > 1) " and ${count - 1} more" else ""} · ${formatBytes(totalBytes)}",
                    "receive",
                    0L,
                    0L,
                    false,
                    listOf(
                        Notification.Action.Builder(
                            android.R.drawable.ic_menu_send,
                            "Accept",
                            offerDecisionIntent(incomingId, true)
                        ).build(),
                        Notification.Action.Builder(
                            android.R.drawable.ic_menu_close_clear_cancel,
                            "Reject",
                            offerDecisionIntent(incomingId, false)
                        ).build()
                    )
                )
                notificationManager().notify(incomingId.hashCode(), notification)
            }
            "progress" -> {
                val progress = event.optJSONObject("progress") ?: JSONObject()
                val transferId = progress.optString("transferId")
                val peer = progress.optString("peerName", "Nearby device")
                val currentItem = progress.optString("currentItem")
                val status = progress.optString("status")
                when (status) {
                    "transferring" -> {
                        val notification = eventNotification(
                            "Transferring with $peer",
                            currentItem.ifEmpty { "File transfer in progress" },
                            "transfers",
                            progress.optLong("totalBytes"),
                            progress.optLong("transferredBytes"),
                            true
                        )
                        notificationManager().notify(notificationId(transferId), notification)
                    }
                    "completed" -> showEventNotification(
                        notificationId(transferId),
                        "Transfer complete",
                        currentItem.ifEmpty { "Files from/to $peer are ready" },
                        "transfers"
                    )
                    "failed" -> showEventNotification(
                        notificationId(transferId),
                        "Transfer failed",
                        progress.optString("error", "Could not complete the transfer"),
                        "transfers"
                    )
                    "cancelled" -> showEventNotification(
                        notificationId(transferId),
                        "Transfer cancelled",
                        "Transfer with $peer was cancelled",
                        "transfers"
                    )
                }
            }
        }
        sendBroadcast(
            Intent(ACTION_NATIVE_EVENT)
                .setPackage(packageName)
                .putExtra(EXTRA_EVENT_JSON, eventJson)
        )
    }

    override fun onTaskRemoved(rootIntent: Intent?) {
        // Keep transfers running in the background when the app is swiped
        // away; sharing stops only via the notification's Stop action.
    }

    override fun onDestroy() {
        if (offerReceiverRegistered) {
            try {
                unregisterReceiver(offerDecisionReceiver)
            } catch (error: RuntimeException) {
                Log.w("DeUnic", "Offer receiver unregister failed", error)
            }
            offerReceiverRegistered = false
        }
        executor.execute {
            try {
                DeUnicNative.setEventBridge(null)
                DeUnicNative.stopSharing()
            } catch (error: RuntimeException) {
                Log.e("DeUnic", "Native sharing shutdown failed", error)
            }
        }
        executor.shutdown()
        try {
            multicastLock?.release()
        } catch (error: RuntimeException) {
            Log.w("DeUnic", "Multicast lock release failed", error)
        }
        multicastLock = null
        stopForeground(STOP_FOREGROUND_REMOVE)
        super.onDestroy()
    }

    override fun onBind(intent: Intent?): IBinder? = null

    private fun registerOfferReceiver() {
        if (offerReceiverRegistered) return
        val filter = IntentFilter(ACTION_OFFER_DECISION)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            registerReceiver(offerDecisionReceiver, filter, Context.RECEIVER_NOT_EXPORTED)
        } else {
            @Suppress("DEPRECATION")
            registerReceiver(offerDecisionReceiver, filter)
        }
        offerReceiverRegistered = true
    }

    private fun offerDecisionIntent(incomingId: String, accept: Boolean): PendingIntent {
        val intent = Intent(ACTION_OFFER_DECISION).apply {
            setPackage(packageName)
            putExtra(EXTRA_INCOMING_ID, incomingId)
            putExtra(EXTRA_ACCEPT, accept)
        }
        val flags = PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        val requestCode = incomingId.hashCode() * 2 + if (accept) 1 else 0
        return PendingIntent.getBroadcast(this, requestCode, intent, flags)
    }

    private fun acquireMulticastLock() {
        val wifi = applicationContext.getSystemService(WIFI_SERVICE) as? WifiManager
        multicastLock = wifi?.createMulticastLock("deunic-discovery")?.apply {
            setReferenceCounted(false)
            try {
                acquire()
            } catch (error: RuntimeException) {
                Log.w("DeUnic", "Could not acquire multicast lock", error)
            }
        }
    }

    private fun deviceDisplayName(): String {
        val parts = listOf(Build.MANUFACTURER, Build.MODEL).filter { it.isNotBlank() }
        return parts.joinToString(" ").ifEmpty { "DeUnic Android" }
    }

    private fun createChannels() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) return
        val manager = notificationManager()
        manager.createNotificationChannel(
            NotificationChannel(
                SERVICE_CHANNEL_ID,
                "Background file sharing",
                NotificationManager.IMPORTANCE_LOW
            )
        )
        manager.createNotificationChannel(
            NotificationChannel(
                EVENT_CHANNEL_ID,
                "File transfer updates",
                NotificationManager.IMPORTANCE_DEFAULT
            )
        )
    }

    private fun notificationManager(): NotificationManager =
        getSystemService(NOTIFICATION_SERVICE) as NotificationManager

    private fun serviceNotification(message: String): Notification =
        Notification.Builder(this, SERVICE_CHANNEL_ID)
            .setSmallIcon(android.R.drawable.stat_sys_upload_done)
            .setContentTitle("DeUnic is available")
            .setContentText(message)
            .setOngoing(true)
            .setContentIntent(contentIntent("devices"))
            .addAction(
                android.R.drawable.ic_media_pause,
                "Stop sharing",
                PendingIntent.getService(
                    this,
                    0,
                    Intent(this, TransferForegroundService::class.java).setAction(ACTION_STOP),
                    PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
                )
            )
            .build()

    private fun updateServiceNotification(message: String) {
        notificationManager().notify(SERVICE_NOTIFICATION_ID, serviceNotification(message))
    }

    private fun showEventNotification(id: Int, title: String, text: String, view: String) {
        notificationManager().notify(id, eventNotification(title, text, view))
    }

    private fun eventNotification(
        title: String,
        text: String,
        view: String,
        total: Long = 0,
        transferred: Long = 0,
        ongoing: Boolean = false,
        actions: List<Notification.Action> = emptyList()
    ): Notification {
        val builder = Notification.Builder(this, EVENT_CHANNEL_ID)
            .setSmallIcon(android.R.drawable.stat_sys_upload_done)
            .setContentTitle(title)
            .setContentText(text)
            .setStyle(Notification.BigTextStyle().bigText(text))
            .setContentIntent(contentIntent(view))
            .setAutoCancel(!ongoing)
            .setOngoing(ongoing)
        actions.forEach { builder.addAction(it) }
        if (ongoing && total > 0) {
            val max = minOf(total, Int.MAX_VALUE.toLong()).toInt().coerceAtLeast(1)
            val current = minOf(transferred, max.toLong()).toInt()
            builder.setProgress(max, current, false)
        }
        return builder.build()
    }

    private fun contentIntent(view: String): PendingIntent {
        val intent = Intent(this, MainActivity::class.java)
            .putExtra(EXTRA_OPEN_VIEW, view)
            .addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP)
        return PendingIntent.getActivity(
            this,
            view.hashCode(),
            intent,
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        )
    }

    private fun notificationId(transferId: String): Int =
        (transferId.hashCode() and 0x7fffffff).coerceAtLeast(1)

    private fun formatBytes(bytes: Long): String {
        if (bytes < 1024) return "$bytes B"
        val units = arrayOf("KB", "MB", "GB", "TB")
        var amount = bytes.toDouble()
        var index = -1
        do {
            amount /= 1024.0
            index++
        } while (amount >= 1024 && index < units.lastIndex)
        return "%.1f %s".format(amount, units[index])
    }

    companion object {
        const val ACTION_NATIVE_EVENT = "com.deunic.app.NATIVE_TRANSFER_EVENT"
        const val EXTRA_EVENT_JSON = "eventJson"
        const val EXTRA_OPEN_VIEW = "openView"
        private const val ACTION_OFFER_DECISION = "com.deunic.app.OFFER_DECISION"
        private const val EXTRA_INCOMING_ID = "incomingId"
        private const val EXTRA_ACCEPT = "accept"
        private const val ACTION_STOP = "com.deunic.app.STOP_TRANSFER_SERVICE"
        private const val SERVICE_CHANNEL_ID = "deunic_background"
        private const val EVENT_CHANNEL_ID = "deunic_transfer_events"
        private const val SERVICE_NOTIFICATION_ID = 47777
    }
}

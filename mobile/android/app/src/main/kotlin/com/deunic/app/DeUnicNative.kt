package com.deunic.app

object DeUnicNative {
    init {
        System.loadLibrary("deunic_native")
    }

    external fun authenticate(
        databasePath: String,
        method: String,
        email: String,
        password: String
    ): String

    external fun setEventBridge(bridge: Any?)

    external fun startSharing(
        dataDir: String,
        receiveDir: String,
        deviceName: String,
        platform: String
    ): String

    external fun stopSharing()

    external fun listDevices(): String

    external fun sendFiles(paths: Array<String>, deviceIds: Array<String>): String

    external fun cancelTransfer(transferId: String): Boolean

    external fun retryTransfer(transferId: String): Boolean

    external fun dismissTransfer(transferId: String): Boolean

    external fun clearFinishedTransfers(): Int

    external fun listTransfers(): String

    external fun listIncoming(): String

    external fun respondIncoming(incomingId: String, accept: Boolean)

    external fun requestPairing(deviceId: String): Boolean

    external fun respondPairing(incomingId: String, accept: Boolean)

    external fun unpair(deviceId: String): Boolean
}

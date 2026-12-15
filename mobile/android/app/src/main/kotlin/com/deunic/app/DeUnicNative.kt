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
}

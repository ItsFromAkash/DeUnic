package com.deunic.app;

public final class DeUnicNative {
    static {
        System.loadLibrary("deunic_native");
    }

    public static native String authenticate(
        String databasePath,
        String method,
        String email,
        String password
    );
}

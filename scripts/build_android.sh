#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEVICE="${ANDROID_DEVICE:-192.168.43.1:5555}"

if [[ "${1:-}" != "" && "${1}" != "--build-only" ]]; then
    echo "Usage: $0 [--build-only]" >&2
    exit 2
fi

if [[ -z "${ANDROID_HOME:-}" && -d "${HOME}/Android/Sdk" ]]; then
    export ANDROID_HOME="${HOME}/Android/Sdk"
fi

java_major() {
    local java_bin="$1"
    "$java_bin" -version 2>&1 |
        sed -nE 's/.*version "([0-9]+).*/\1/p' |
        head -n 1
}

if [[ -n "${JAVA_HOME:-}" ]]; then
    CURRENT_JAVA="$(java_major "${JAVA_HOME}/bin/java")"
else
    CURRENT_JAVA="$(java_major "$(command -v java)")"
fi
if [[ -z "${CURRENT_JAVA}" || "${CURRENT_JAVA}" -gt 23 ]]; then
    for candidate in /usr/lib/jvm/java-21-openjdk-amd64 /usr/lib/jvm/java-17-openjdk-amd64; do
        if [[ -x "${candidate}/bin/java" && -x "${candidate}/bin/jlink" ]]; then
            export JAVA_HOME="${candidate}"
            break
        fi
    done
fi

cd "${ROOT}"

if [[ ! -d ui/node_modules ]]; then
    npm --prefix ui ci
fi
cd mobile/android
./gradlew --no-daemon assembleDebug
APK="app/build/outputs/apk/debug/app-debug.apk"
if [[ ! -f "${APK}" ]]; then
    echo "APK was not produced: ${APK}" >&2
    exit 1
fi
if [[ "${1:-}" == "--build-only" ]]; then
    echo "Built ${APK}"
    exit 0
fi
adb connect "${DEVICE}" >/dev/null 2>&1 || true
if ! adb -s "${DEVICE}" get-state 2>/dev/null | grep -q '^device$'; then
    echo "ADB device is not available: ${DEVICE}" >&2
    exit 1
fi
adb -s "${DEVICE}" install -r "${APK}"
adb -s "${DEVICE}" shell am force-stop com.deunic.app.debug
adb -s "${DEVICE}" shell monkey -p com.deunic.app.debug 1

# DeUnic

DeUnic shares one C++ authentication core and one React UI between native hosts:

- **Linux and Windows desktop:** CEF.
- **Android:** the Android OS WebView and JNI.
- **Core:** `core/include/DeUnicCore.h` and `core/src/DeUnicCore.cpp`.
- **React:** `ui/`, including the shared bridge in `ui/src/bridge.ts`.

Platform-specific storage and password-hashing adapters implement the interfaces
used by the shared core. The full architecture and request/response paths are
documented in Sinhala in [map.md](map.md).

## Common commands

Run these commands from the project root:

| Command | What it does |
| --- | --- |
| `make build-linux` | Build the React UI and Linux CEF desktop executable without launching it. |
| `make linux` | Run the already-built Linux desktop app. |
| `make build-android` | Build the Android debug APK, install it on the selected phone, and launch it. |
| `make test-core` | Build and run the shared C++ core tests. |

`make build` aliases `make build-linux`; `make android` aliases
`make build-android`. Android uses `192.168.43.1:5555` by default; set
`ANDROID_DEVICE` to select another ADB device.

## Linux desktop (CEF)

Install CMake, a C++20 compiler, Node.js/npm, SQLite development headers,
OpenSSL development headers, and Python 3.12. The build helper obtains the
matching standard CEF distribution (about 0.5 GB) from Spotify's CEF CDN into
the ignored `third_party/cef/` directory, builds the React bundle and desktop
app, then runs it:

The equivalent build-only script is `./scripts/build_linux.sh --build-only`.
Running `./scripts/build_linux.sh` directly builds and then starts the app.

The `make linux` launcher defaults CEF's temporary sockets/files to `/tmp`. Set
`DEUNIC_CEF_TMPDIR` to another writable temporary directory if needed.
Linux disables VA-API video decode/encode but keeps GPU compositing enabled for
responsive resizing. If the graphics driver still prevents rendering, try
`DEUNIC_CEF_DISABLE_GPU=1 make linux` for a software-rendering fallback; this
can increase CPU usage during resize and is not enabled by default.
On Linux, CEF utility subprocesses skip the app callback object; the shared core
and SQLite repository are initialized only in the browser process on every
desktop platform. The UI also reserves a stable scrollbar gutter and uses a
matching native view background to reduce visible layout shifts and blank
flashes while resizing.

## Windows desktop (CEF)

Use Visual Studio 2022 with the C++ workload, CMake, Node.js/npm, Python, and
vcpkg. Set `VCPKG_ROOT` to the vcpkg checkout; the root manifest installs SQLite
and OpenSSL. Run from a Developer PowerShell or Command Prompt:

```bat
scripts\build_windows.bat
```

The script downloads the Windows CEF distribution when needed, builds the UI and
app, stages the CEF runtime resources and UI beside the executable, and launches
the app.

## Android WebView

Install Android Studio/SDK platform 36, NDK 26.1.10909125, CMake 3.22.1, JDK 21,
Node.js/npm, and ADB. The default deploy target is the connected device
`192.168.43.1:5555`; override it with `ANDROID_DEVICE` when needed:

```bash
./scripts/build_android.sh
```

The Gradle app task builds the React bundle into generated build assets, compiles
the shared core plus JNI with the NDK, installs the isolated
`com.deunic.app.debug` APK, and launches it. The release package ID remains
`com.deunic.app`.

## Core checks

The dependency-free core tests can be run on Linux with:

```bash
make test-core
```

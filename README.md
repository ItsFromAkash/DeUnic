# DeUnic

DeUnic is a cross-platform authentication demo built around one shared C++ core
and one React user interface. Native desktop and Android shells connect the UI
to platform-specific storage and password-hashing adapters.

> **Project scope:** DeUnic stores accounts locally on the device. It is not a
> production identity provider, does not synchronize accounts between devices,
> and does not include a server or account recovery flow.

## Supported platforms

| Platform | Native host | Status |
| --- | --- | --- |
| Linux desktop | CEF (Chromium Embedded Framework) | Build and run scripts provided |
| Windows desktop | CEF | Build and run script provided |
| Android | Kotlin, Android WebView, and JNI | Build, install, and launch script provided |
| macOS / iOS | — | No native host is currently included |

The React UI is a web application embedded in these native hosts; this project
does not use React Native.

## Architecture

```text
React UI (ui/)
      │ asynchronous JSON request/reply
      ├── Linux/Windows: CEF message router
      └── Android: WebView JavaScript interface → Kotlin → JNI
                              │
                    Shared C++ core (core/)
                    ├── UserRepository interface
                    └── PasswordHasher interface
                              │
          ┌───────────────────┴────────────────────┐
          │                                        │
   Desktop adapters                         Android adapters
   SQLite + OpenSSL                         SQLite + native C++
```

The core owns shared registration and login rules. Platform adapters provide
the storage and hashing implementations, so those rules are not duplicated in
the desktop and Android hosts.

## Technology overview

- **C++20 and CMake** — shared authentication logic, native platform
  integrations, and native builds.
- **React, TypeScript, Vite, and Tailwind CSS** — the shared UI and its
  production bundle.
- **CEF** — embeds the UI in Linux and Windows desktop applications.
- **Android WebView, Kotlin, and JNI** — embeds the UI and calls the shared C++
  core on Android.
- **SQLite** — stores local account records.
- **OpenSSL** — provides desktop password hashing and secure random bytes.
  Android includes a C++ password-hashing implementation.

## Getting started

Commands below assume you are in the repository root.

### Linux desktop

Install a C++20 compiler, CMake 3.24 or newer, Node.js/npm, Python 3, SQLite
development headers, and OpenSSL development headers.

```bash
# Build the React UI and Linux CEF application without launching it
make build-linux

# Launch the application after it has been built
make linux
```

The build helper downloads the standard Linux CEF distribution into the ignored
`third_party/cef/` directory when it is not already present. The CEF download is
large. To build and launch in one step, run `./scripts/build_linux.sh`.

The Linux executable and launch helpers use `/tmp` for CEF temporary files by
default. To choose another writable directory, set `DEUNIC_CEF_TMPDIR`. If GPU
rendering causes problems, try `DEUNIC_CEF_DISABLE_GPU=1 make linux`; software
rendering may use more CPU.

### Windows desktop

Install Visual Studio 2022 with the C++ workload, CMake, Node.js/npm, Python,
and vcpkg. Set `VCPKG_ROOT` to your vcpkg checkout, then run this from a
Developer PowerShell or Command Prompt:

```bat
scripts\build_windows.bat
```

The vcpkg manifest installs SQLite and OpenSSL. The script downloads the
Windows CEF distribution if needed, builds the UI and application, stages the
runtime files, and launches the app.

### Android

Install Android Studio and the Android SDK, Android SDK Platform 36, NDK
26.1.10909125, CMake 3.22.1, JDK 21, Node.js/npm, and ADB. Connect a device
with USB debugging enabled or configure an ADB-over-network target.

```bash
./scripts/build_android.sh
```

The script builds the React assets and debug APK, installs it, and launches it.
It defaults to `IP:Port`; set `ANDROID_DEVICE` to your device's ADB
serial or `ip:port` to use another target:

```bash
ANDROID_DEVICE=your-device-serial ./scripts/build_android.sh
```

The Android host is implemented in Kotlin and embeds the shared React UI in a
WebView. Its Kotlin-to-native bridge calls the shared C++ authentication core
through JNI; Android-specific storage and password hashing are implemented in
C++.

The debug application ID is `com.deunic.app.debug`; the release application
ID is `com.deunic.app`.

### Shared C++ core tests

The core tests use test doubles for storage and password hashing and do not
require CEF or Android:

```bash
make test-core
```

### GitHub Actions

The desktop CI workflow runs on every push and pull request. It builds the
Linux and Windows desktop applications, runs the shared C++ core tests, and
lints the UI. To see the result, open the repository on GitHub and select the
**Actions** tab. The workflow builds the apps but does not launch their
graphical windows.

## Data and security notes

- Account records are stored in a local SQLite database. Desktop uses the
  operating system's user-data directory; Android uses app-private storage.
- Passwords are stored as salted PBKDF2-HMAC-SHA256 hashes, not as plaintext.
  **Hashing is not encryption:** the database itself is not encrypted by this
  mechanism.
- Desktop uses OpenSSL for password hashing. Android has a project-local
  implementation of SHA-256, HMAC, and PBKDF2; hand-maintained cryptographic
  code should receive careful independent review before any production use.
- The desktop CEF configuration currently disables Chromium's sandbox. Do not
  treat this demo as production-ready or load remote/untrusted web content in
  the CEF window.
- This project has no remote authentication service, account recovery, or
  synchronization. The implementation and tests are a learning/demo baseline,
  not a security certification.

## Local network sharing status

The repository now includes the shared discovery and filesystem foundation:

- UDP broadcast/multicast discovery for desktop devices
- Device de-duplication and stale-device removal
- Relative-path validation and traversal protection
- Recursive folder/file manifest construction
- Streaming SHA-256 helper with a 64 KB buffer
- CEF and Android generic native bridge hooks
- React Nearby Devices, Send, Receive, and Transfer Manager screens

Secure pairing, TLS, TCP streaming transfers, incoming authorization, and
resumable transfers are not complete. The UI intentionally does not claim or
show fabricated transfer progress. See `Doc/map.md` section 9 for platform and
security limitations.

## Repository layout

```text
core/
  include/            Public shared C++ core API
  src/                Shared authentication rules
  tests/              Core tests
desktop/
  include/            Desktop CEF and storage headers
  src/                Linux/Windows CEF host and desktop adapters
mobile/android/       Android WebView, Kotlin/JNI bridge, and native adapters
ui/                   Shared React + TypeScript frontend
scripts/              Build, deploy, and CEF download helpers
third_party/cef/      Downloaded CEF SDK (not committed)
build/                Generated native build output (not committed)
```

## Documentation

- [Architecture and request-flow map](map.md) — detailed project map (currently
  written in Sinhala).
- [Master study prompt](MASTER_STUDY_PROMPT.md) — a staged guide for learning
  the technologies and reading the source.
- [License](LICENSE) — PolyForm Noncommercial License 1.0.0. Review its terms
  before using, distributing, or contributing to the project.

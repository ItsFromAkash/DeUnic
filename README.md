<p align="center"><img src="assets/banners/readme-banner.png" alt="DeUnic" width="100%" /></p>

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
default. On Linux the app renders with software GPU compositing by default:
the UI is a static list view, and on machines whose VA-API/Vulkan driver
cannot initialize, Chromium's GPU process otherwise aborts and restarts in a
loop that looks like the app pegging a CPU core. Set
`DEUNIC_CEF_ENABLE_GPU=1` to opt back into hardware acceleration, or
`DEUNIC_CEF_DISABLE_GPU=1` to force software rendering explicitly.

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

LAN sharing is implemented in the shared C++ core and used by both the
desktop and Android hosts:

- Automatic discovery with no manual IP entry: UDP subnet broadcast and
  multicast (`239.255.80.85:47777`) on every LAN interface, plus a unicast
  subnet-scan fallback every 12 seconds for networks that filter
  broadcast/multicast. Devices heartbeat every 3 seconds and are removed
  after 15 seconds without a heartbeat. Announcements are validated
  strictly (version, device id, transfer port, SHA-256 fingerprint), and
  the `deunic_lan_peer` test harness announces itself as a test peer
  (`kind=test`, `Linux-test` platform) that real apps never list, so a
  leftover test receiver cannot appear as a device.
- Any device can send files or folders to any listed device
  (desktop/mobile in any direction). Transfers are TLS-encrypted, the
  receiver gets an Accept/Reject prompt (on Android also as notification
  actions), and nothing downloads before Accept. Accepting also trusts the
  peer's TLS fingerprint; explicit 6-digit pairing is still available.
  Finished transfers can be dismissed individually or cleared in bulk, and
  the in-memory history is capped so it cannot grow without bound.
- Binary chunked streaming with per-file SHA-256 verification (persisted
  and re-checked), automatic per-item retry on hash mismatch, resume from
  the receiver's `.part` file, and cancel/retry.
- Desktop: the download folder is chosen in Settings with the native
  folder picker and remembered between restarts.
- Android: received files appear in the in-app Gallery (preview, save to
  device storage, delete). Transfers run in a foreground service holding a
  Wi-Fi multicast lock, with notifications for incoming requests, live
  progress, and completion.

Firewall notes: desktop firewalls must allow inbound UDP 47777 and TCP
47778 on private/home networks (Windows Firewall prompt, or
`sudo ufw allow 47777/udp` / `sudo ufw allow 47778/tcp` on Linux). Some
routers' client isolation blocks device-to-device traffic entirely; no app
setting can override that. There is no iOS host in this repository yet, so
iOS Local Network permission handling applies only once one exists.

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

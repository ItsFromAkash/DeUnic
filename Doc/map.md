# DeUnic ව්‍යාපෘති සිතියම

මෙම ලේඛනය DeUnic හි folder සැලැස්ම, එකිනෙකට සම්බන්ධ වන කොටස් සහ React සිට
මෙහෙයුම් පද්ධතිය දක්වා ඉල්ලීමක් ගමන් කරන ආකාරය සරලව පැහැදිලි කරයි.

Linux/Windows CEF window එකේ browser view එක fill layout එකෙන් window එකට
සමමුහුර්ත වේ. Vite ES modules `file://` යටතේ load වීමට local file access
අවසර දී ඇති අතර CEF request handler එක page navigation packaged `index.html`
වෙත පමණක් සීමා කරයි. Linux හි VA-API video decode/encode අක්‍රිය කර ඇත;
UI compositing සඳහා GPU acceleration එයින් අක්‍රිය නොවේ.
CEF subprocess එකක් මුලින්ම `CefExecuteProcess` හරහා යයි; shared Core සහ
SQLite repository සකස් කරන්නේ browser process එක සඳහා පමණි. Linux utility
subprocess වලට app callback object එකක් නොදෙන අතර, UI එක scrollbar gutter එක
ස්ථාවරව තබාගෙන native view එකට page එකේ පසුබිම් වර්ණයම යොදයි.
Driver එකෙන් rendering ගැටලුවක් ඇතිනම් `DEUNIC_CEF_DISABLE_GPU=1 make linux`
යොදා software fallback පරීක්ෂා කළ හැක. එය resize වෙලාවේ CPU භාවිතය වැඩි කළ
හැකි බැවින් default එක ලෙස සක්‍රිය කර නැත. `libva` driver probe පණිවිඩය
non-fatal විය හැක; එය React UI load වීමේ ගැටලුවට හේතුව නොවේ.

## 1. ව්‍යාපෘති ගස

```text
DeUnic/
├── Makefile                         # Linux/Android build, run සහ core test commands
├── CMakeLists.txt                   # Shared C++ core සහ Linux/Windows CEF build
├── CMakePresets.json                # CMake configure/build/test preset
├── vcpkg.json                       # Windows desktop SQLite සහ OpenSSL dependencies
├── core/                            # Platform-independent C++ business logic
│   ├── CMakeLists.txt
│   ├── include/DeUnicCore.h          # Repository/Hasher interfaces සහ public API
│   ├── src/DeUnicCore.cpp            # Login, registration සහ input validation
│   └── tests/DeUnicCoreTest.cpp      # Shared core tests
├── ui/                              # සියලු native shell සඳහා එකම React UI
│   ├── package.json
│   ├── index.html
│   └── src/
│       ├── App.tsx                   # Login/register තිරය සහ form behavior
│       ├── main.tsx                  # React app entry point
│       └── bridge.ts                 # CEF, Android WebView සහ WebKit bridge
├── desktop/src/                     # Linux/Windows desktop CEF host සහ adapters
│   ├── DeUnicCefApp.h/.cpp           # CEF window, browser සහ query routing
│   ├── DesktopStorage.h/.cpp         # SQLite repository සහ OpenSSL password hasher
│   ├── main_linux.cpp                # Linux process entry point
│   └── main_win.cpp                  # Windows process entry point
├── mobile/android/                  # Android OS WebView සහ JNI host
│   ├── settings.gradle
│   ├── build.gradle
│   └── app/
│       ├── build.gradle              # React asset build/package Gradle tasks
│       └── src/main/
│           ├── AndroidManifest.xml
│           ├── java/com/deunic/app/
│           │   ├── MainActivity.java # WebView, local assets සහ JS interface
│           │   └── DeUnicNative.java # Java-to-JNI method declaration
│           └── cpp/
│               ├── CMakeLists.txt    # NDK build; shared core සහ SQLite amalgamation
│               ├── jni_bridge.cpp    # JNI input/output adapter
│               ├── android_repository.cpp/.hpp
│               └── android_password_hasher.cpp/.hpp
├── scripts/
│   ├── build_linux.sh                # Linux UI + CEF build; විකල්පයෙන් run කිරීම
│   ├── build_android.sh              # APK build, install සහ phone launch
│   ├── build_windows.bat             # Windows CEF build සහ run
│   └── download_cef.py               # Spotify CEF CDN වෙතින් SDK ලබාගැනීම
├── third_party/cef/                 # Download කරන CEF SDK; source control නොකරයි
├── build/                            # CMake/Gradle outputs; source control නොකරයි
└── README.md                         # ඉක්මන් setup සහ build උපදෙස්
```

`third_party/cef/`, `build/`, `ui/node_modules/` සහ React build output යනු
ස්වයංක්‍රීයව සාදන හෝ බාගත කරන දේවල්ය. ඒවා C++ core source නොවන නිසා source
folders තුළ පිටපත් කර තබා නැත. Android React assets ද `app/src/main` තුළ නොව
`app/build/generated/deunicAssets/` යටතේ build වෙලාවේ සෑදේ.

## 2. කොටස් තුන එකට වැඩ කරන ආකාරය

DeUnic හි “Platform” සහ “WebView” යනුවෙන් වෙන්වූ root folders නැත. ඒවායේ
වගකීම් platform shell එකට අදාළ තැන්වල තබා ඇත:

| කොටස | වගකීම | කේතය |
| --- | --- | --- |
| **Core Engine** | Email/password පරීක්ෂා කිරීම, register/login තීරණය සහ පොදු ප්‍රතිඵලය | `core/` |
| **Platform adapter** | Core එකට storage සහ password-hashing සේවා සැපයීම | `desktop/src/DesktopStorage.*`, `mobile/android/app/src/main/cpp/android_*` |
| **Web UI / WebView** | React UI පෙන්වා native shell එකට request යැවීම | `ui/`; Android හි `MainActivity.java`; desktop හි CEF host |

Core එකට Android, Windows, SQLite හෝ OpenSSL header අවශ්‍ය නැත. එය
`UserRepository` සහ `PasswordHasher` interfaces පමණක් දනී. Platform adapter
එම interfaces implement කර core constructor එකට යොදයි. ඒ නිසා login නීති
එකම C++ implementation එකක පවතින අතර database/random/hash වැනි platform
විස්තර වෙන වෙනම adapters තුළ පවතී.

### Desktop සම්බන්ධතාව

Linux සහ Windows හි **CEF** යනු React bundle එක පෙන්වන Chromium shell එකයි.
`DeUnicCefApp.cpp` browser window එක සාදා, CEF Message Router හරහා JavaScript
query එක native C++ වෙත යොමු කරයි. Desktop storage adapter SQLite සහ OpenSSL
භාවිත කරයි. CEF runtime files සහ React `dist` files executable එක අසලට copy
කරන නිසා build output එකට UI/runtime resources ඇත. Browser view එක window එකේ
පළල/උසට සමානව යාවත්කාලීන කිරීමට CEF fill layout භාවිත කරයි. Custom React
window එකට CEF Alloy runtime style යොදා Chrome tab/toolbar කොටස් අමතරව
render නොකරයි. Linux හි `VaapiVideoDecoder` සහ `VaapiVideoEncoder` පමණක්
අක්‍රිය කරයි; GPU
compositing хэвээр තබා UI resize සඳහා software-only rendering බල නොකරයි.

### Android සම්බන්ධතාව

Android හි **OS WebView** React bundle එක local application assets ලෙස පෙන්වයි.
`MainActivity.java` හි `@JavascriptInterface` method එක JS request එක ලබාගෙන
`org.json.JSONObject` මගින් කියවයි. `DeUnicNative.java` JNI වෙත typed fields
යවන අතර `jni_bridge.cpp` ඒවා shared core එකට යොමු කරයි. Android adapter SHA-256 checksum එකෙන් verify කරන SQLite 3.49.1 amalgamation
සහ Android password hasher භාවිත කරයි.

## 3. ඉල්ලීම සහ පිළිතුර ගමන් කරන සම්පූර්ණ සිතියම

### Desktop: React → CEF → Core → OS/storage

```text
ui/src/App.tsx
  └─ requestAuthentication(method, email, password)
      └─ ui/src/bridge.ts
          └─ window.cefQuery(JSON.stringify({ id, method, email, password }))
              └─ CEF renderer-side Message Router
                  └─ CEF IPC → browser process
                      └─ desktop/src/DeUnicCefApp.cpp : Client::OnQuery
                          └─ deunic::DeUnicCore::authenticate(...)
                              ├─ DesktopUserRepository
                              │   └─ SQLite → users.sqlite3
                              └─ DesktopPasswordHasher
                                  └─ OpenSSL PBKDF2-HMAC-SHA256 / secure random
```

ප්‍රතිචාරය එම මාර්ගයෙන් ආපසු යයි:

```text
Core AuthReply
  → CEF dictionary/JSON
  → Message Router callback success/failure
  → bridge.ts හි pending request එක resolve/reject
  → App.tsx හි UI පණිවිඩය
```

### Android: React → OS WebView → JNI → Core → OS/storage

```text
ui/src/App.tsx
  └─ requestAuthentication(method, email, password)
      └─ ui/src/bridge.ts
          └─ window.DeUnic.postMessage(JSON.stringify({ id, method, email, password }))
              └─ MainActivity.java : @JavascriptInterface postMessage
                  ├─ JSONObject මගින් request fields කියවීම
                  └─ DeUnicNative.authenticate(databasePath, method, email, password)
                      └─ JNI → jni_bridge.cpp
                          └─ deunic::DeUnicCore::authenticate(...)
                              ├─ AndroidUserRepository
                              │   └─ SQLite amalgamation → app-private users.sqlite3
                              └─ AndroidPasswordHasher
                                  └─ PBKDF2-HMAC-SHA256 / OS random source
```

Android ප්‍රතිචාරය ආපසු එන මාර්ගය:

```text
Core AuthReply
  → JNI JSON response
  → MainActivity JSONObject මගින් JSON validate කිරීම
  → WebView.evaluateJavascript(window.__deunicResolve(id, reply))
  → bridge.ts හි pending Promise resolve/reject
  → App.tsx හි සාර්ථක/දෝෂ පණිවිඩය
```

Bridge එක සෑම request එකකටම ID එකක් සාදා Promise එක pending map එකක තබයි.
CEF හි callback එක හෝ Android හි `__deunicResolve` එම ID එකට ප්‍රතිචාරය
සම්බන්ධ කරයි. තත්පර 15ක් ඇතුළත ප්‍රතිචාරයක් නොලැබුණොත් UI එක timeout දෝෂයක්
පෙන්වයි. Browser එකේ native bridge එකක් නොමැති විට request යැවීම වෙනුවට පැහැදිලි
දෝෂයක් ලැබේ.

## 4. Core සහ platform සීමාව

`DeUnicCore` වෙත repository සහ hasher references constructor එකෙන් ලැබේ.
Registration එක email normalize/validate කර, password නීති පරීක්ෂා කර, hash
කරන ලද credential එක repository එකට ලියයි. Login එක repository වෙතින් salt/hash
ගෙන password verify කරයි. Core එක SQLite query හෝ OS API සෘජුව කැඳවන්නේ නැත.

Desktop සහ Android දෙකේම SQLite තුළ plaintext password වෙනුවට salt සහ
PBKDF2-HMAC-SHA256 digest පමණක් තබයි. මෙය password hashing මිස database
encryption නොවේ. Database file එක desktop හි user data directory තුළත් Android
හි app-private storage තුළත් පවතී.

> **සටහන:** දැනට CEF ආරම්භයේදී Chromium sandbox එක අක්‍රිය කර ඇත. UI එක
> package කරන ලද local React files පමණක් load කළත්, එය වෙනස් නොකර remote හෝ
> විශ්වාස නොකළ web content load නොකරන්න. Production distribution එකකට පෙර
> Linux/Windows දෙකේම sandbox runtime configuration සකස් කර වෙනම පරීක්ෂා කළ යුතුය.

## 5. Build සහ run

Project root එකේ සිට:

```bash
make build-linux     # React UI + Linux CEF binary build පමණි
make linux           # දැනට build කළ Linux binary එක run කරයි
make build-android   # Android debug APK build කර phone එකට install/run කරයි
make test-core       # Shared C++ core tests
```

Android සඳහා default ADB device එක `192.168.43.1:5555` වේ. වෙනත් phone එකක්
සඳහා `ANDROID_DEVICE=serial make build-android` යොදන්න. CEF temporary
directory එක වෙනස් කිරීමට `DEUNIC_CEF_TMPDIR=/path make linux` යොදන්න.

## 6. දැනට සපයන platform සහ නොසපයන දේ

- Linux: CEF desktop build/run.
- Windows: CEF desktop source/build script ඇත; මෙම Linux පරිසරයෙන් Windows
  executable එක පරීක්ෂා කළ නොහැක.
- Android: OS WebView + JNI build/install/run.
- macOS සහ iOS සඳහා native shell/build implementation තවම මෙම ව්‍යාපෘතියේ නැත.

අලුත් platform එකක් එක් කරන විට අලුත් host සහ `UserRepository`/`PasswordHasher`
adapter එකක් ලියන්න. Core authentication නීති නැවත වෙනත් platform folder එකක
පිටපත් නොකරන්න.

# 7. Performance audit සහ major optimizations

## අධික CPU/Memory වීමේ ප්‍රධාන අනාවරණ

- Login → Register → Login transition එක React application එක නැවත initialize
  නොකරයි. එම navigation එකහි `App.tsx` state එක පමණක් වෙනස් වන අතර CEF
  browser, C++ core, හෝ Android WebView recreation එකක් සිදු නොවේ.
- UI build එකට අවශ්‍ය නොවූ Tailwind, HeroUI, Konsta, shadcn සහ animation CSS
  imports තිබුණු නිසා production CSS bundle එක 580.70 KB (gzip 59.57 KB) දක්වා
  විශාල විය. Browser startup/load time සහ CSS parsing overhead unnecessarily
  වැඩි කරන ප්‍රධාන confirmed issue එක මෙයයි.
- Password hash කිරීම intentional CPU-intensive PBKDF2-HMAC-SHA256 මෙහෙයුමක්.
  Desktop ඉදිරිපිටදී මේක CEF browser/UI execution path එකේ sync ලෙසත් Android
  ධාවනයේදී native bridge thread එකේ sync ලෙසත් ධාවනය වූ අතර auth request
  දීර්ඝ වුණහොත් UI responsiveness අඩු විය හැකි විය.
- Desktop සහ Android එකක සෑම auth request එකකටම SQLite connection එක විවෘත
  කිරීම සහ Desktop constructor එකේ database initialization නිතර repeat වීම
  අවම native overhead එකක් ඇති කළේය.
- React StrictMode development build එකේ mount/effect behavior අමතර
  development-only behavior පෙන්වයි; production bundle එකට StrictMode effect
  duplication නැත.

## 7.1 React/UI optimizations

- [ui/src/index.css](/mnt/C8EAF610EAF5FB10/Projects/DeUnic/ui/src/index.css)
  හි unused framework imports ඉවත් කරන ලදි. UI එක plain CSS සහ Lucide icons
  පමණක් භාවිත කරන බැවින් Tailwind/HeroUI/Konsta/shadcn imports තැබීමක engineering
  benefit එකක් නොතිබුණි.
- [ui/vite.config.ts](/mnt/C8EAF610EAF5FB10/Projects/DeUnic/ui/vite.config.ts)
  හා [ui/package.json](/mnt/C8EAF610EAF5FB10/Projects/DeUnic/ui/package.json)
  වෙතින් unused build/dependency entries ඉවත් කර [ui/package-lock.json]
  (/mnt/C8EAF610EAF5FB10/Projects/DeUnic/ui/package-lock.json) refresh කරන ලදි.
- [ui/src/App.tsx](/mnt/C8EAF610EAF5FB10/Projects/DeUnic/ui/src/App.tsx)
  submit එකක් අතරතුර duplicate form submit කිරීම් `useRef` guard එකෙන් වැළැක්වෙයි.
- Login/Register screen එක state-only mode switch එකක් බැවින් route library,
  remounting, හෝ extra React memoization එකක් එක් නොකිරීම සභ්‍ය engineering
  decision එකක් ලෙස තබන ලදි.

## 7.2 C++/Bridge/SQLite optimizations

- [desktop/src/DeUnicCefApp.cpp]
  (/mnt/C8EAF610EAF5FB10/Projects/DeUnic/desktop/src/DeUnicCefApp.cpp) හි
  CEF auth request එකක් `TID_IO` `CefTask` worker එකකට යවයි. Native reply
  `TID_UI` task එකක් හරහා callback කිරීමට සමපාත කරන ලදි. මේගෙන් PBKDF2 සහ
  SQLite work UI thread එකට බාධා කිරීම් අඩු කරයි.
- CEF සහ Android bridges දෙකටම method, email length, password length validation
  එකතු කරන ලදි.
- [desktop/src/DesktopStorage.cpp]
  (/mnt/C8EAF610EAF5FB10/Projects/DeUnic/desktop/src/DesktopStorage.cpp) සහ
  [desktop/include/DesktopStorage.h]
  (/mnt/C8EAF610EAF5FB10/Projects/DeUnic/desktop/include/DesktopStorage.h)
  desktop SQLite connection එක repository lifetime එකට පවත්වාගෙන යන බවට
  වෙනස් කරන ලදි. Synchronous operations අතර mutex protection එකක් ඇත.
- [mobile/android/app/src/main/cpp/android_repository.cpp]
  (/mnt/C8EAF610EAF5FB10/Projects/DeUnic/mobile/android/app/src/main/cpp/android_repository.cpp)
  හා corresponding header එක Android SQLite connection එකද repository lifetime
  එකට පවත්වයි. Mutex protected operations හරහා create/find calls වලදී
  connection open/close overhead අඩු කෙරේ.
- [mobile/android/app/src/main/kotlin/com/deunic/app/MainActivity.kt]
  (/mnt/C8EAF610EAF5FB10/Projects/DeUnic/mobile/android/app/src/main/kotlin/com/deunic/app/MainActivity.kt)
  Android native auth request එකක් serial background executor එකට යොමු කර,
  simultaneous PBKDF/SQLite work සහ WebView UI thread blocking වලින් protection
  ලබා දී ඇත.

## 7.3 Verified measurements

| Item | Before | After |
| --- | ---: | ---: |
| Production CSS | 580.70 KB (gzip 59.57 KB) | 9.17 KB (gzip 2.91 KB) |
| Production JavaScript | 231.12 KB (gzip 72.92 KB) | 231.18 KB (gzip 72.94 KB) |
| UI production build | 19.00 s | 13.28 s |
| Tailwind/CSS build plugin callback | 16.7 s / 88% | 3.5 s / 26% |
| Core test suite | 1/1 passed | 1/1 passed |
| Linux CEF build | successful baseline target | successful optimized build |
| Android debug APK build | not rebaselined before changes | successful; APK assembled and installed |

CSS bundle එකේ නියම සංඛ්‍යාපූර්ණ reduction එක
`580.70 - 9.17 = 571.53 KB` raw, සහ `59.57 - 2.91 = 56.66 KB` gzip වේ.
JavaScript bundle එකේ වැනි package-level dependencies ඉවත් කළත් plain React
bundle එකේ විශාල වෙනසක් නොමැති බැවින් production JS size එකද roughly stable
විය.

## 7.4 Tests executed

- `npm --prefix ui run build`
- `cmake -S . -B build/core-only -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release`
- `cmake --build build/core-only --parallel`
- `ctest --test-dir build/core-only --output-on-failure`
- `./scripts/build_linux.sh --build-only`
- `./scripts/build_android.sh`
- `git diff --check`
- Linux executable idle smoke launch sample: Linux CEF process දර්ශනය වූ අතර
  122764 KB RSS සහ 4.9% initial process sample එකක් ලැබුණි. මෙය navigation,
  before/after CPU benchmark එකක් නොවන අතර UI interaction profiling නොසිදු වූ
  නිසා actual CPU reduction claim එකක් මෙහිදී නොකරයි.

## 7.5 Confirmed limitations / remaining work

- iOS WKWebView implementation එක මෙම repository එකේ තවම නොමැත.
- Windows executable එක Linux host environment එකෙන් build/run කළ නොහැකි විය.
- Android runtime device එකට build/install වුවද automated Login/Register
  navigation profiler සහ GPU/frame-drop measurements අවසන් වශයෙන් device එකක්
  මත කර නොමැත.
- React Profiler, Chromium tracing, CEF process CPU split, Android WebView
  frame metrics, memory-growth loops සහ repeated-navigation benchmark
  measurements production verification සඳහා ඉතිරි වේ.
- Native authේ PBKDF2 intentionally CPU-heavy function එකයි; security
  compromise නොකිරීම සදහා iteration count එක අඩු නොකර විශේෂයෙන් worker/thread
  offload සහ I/O reuse එක ක්‍රියාත්මක කර ඇත.
- [third_party/cef/](/mnt/C8EAF610EAF5FB10/Projects/DeUnic/third_party/cef/)
  runtime sandbox/remote content policy සහ production signing tasks අනාගත
  release hardening items වේ.

# 8. Runtime performance profiling audit

මෙම කොටස source code වෙනස් නොකර CEF application එකක් live runtime ලෙස
ධාවනය කර collected measurements පමණක් සටහන් කරයි.

## 8.1 Test environment

- OS: Linux `7.0.0-44-generic`
- Architecture: `x86_64`
- CPU: 4 logical CPUs
- Runtime: CEF Chromium `156.0.8078.149`
- Build: `build/linux/deunic`
- UI: `build/linux/ui/index.html`
- Date: 2026-12-15
- Test target: Linux CEF desktop application
- Android runtime, iOS WKWebView runtime, සහ Windows executable මේ environment
  එකෙන් hardware/profile validate කළ නොහැකි විය.

## 8.2 Profiling tools

- `pidstat`: process CPU, RSS සහ context-switch measurements
- `/proc/<pid>/status` සහ `ps`: process/thread/RSS measurements
- CEF DevTools Protocol (`--remote-debugging-port=9222`)
- `SystemInfo.getProcessInfo`: CEF browser/renderer/GPU/network process
  classification
- Browser `Runtime`, `PerformanceObserver`, `MutationObserver`,
  `HeapProfiler.collectGarbage`, සහ `performance.memory`
- CEF application log: startup/loading/GPU errors

## 8.3 Application startup

Controlled 18-second launch measurement එකේ startup process snapshots:

| Time | Process | CPU snapshot | RSS |
| --- | --- | ---: | ---: |
| 1 second | CEF Browser | 54.2% | 203,164 KB |
| 1 second | Renderer candidate | 20.6% | 129,844 KB |
| 1 second | Network Utility | 12.6% | 103,360 KB |
| 5 seconds | CEF Browser | 16.2% | 256,036 KB |
| 14 seconds | CEF Browser | 7.1% | 256,108 KB |

Browser RSS එක startup 1-second snapshot වලින් 203,164 KB සිට 256,108 KB
(approx. 52.9 MB increase) දක්වා වර්ධනය විය. 5 සිට 14 seconds අතර
browser RSS 256,036 KB සිට 256,108 KB අතර تقریب 72 KB පමණ stable විය.

CEF loaded log එක HTTP status `200` ලෙස සාර්ථකයි:
`CEF loaded file:///.../build/linux/ui/index.html (status 200)`.

## 8.4 Actual CEF Login/Register navigation

Actual CEF renderer DevTools Protocol හරහා 100 complete
Login → Register → Login cycles execute කර තත්ත්වය මනින ලදි.

- Total measured time: `3328.9 ms`
- Average per complete cycle: `33.289 ms`
- Frame count: `245`
- Average frame gap: `16.639 ms`
- Maximum frame gap: `16.800 ms`
- Frame gaps >25 ms: `0`
- Frame gaps >50 ms: `0`
- Long tasks: `0`

මුල් 100-cycle sample සමග concurrent process load නියත නොවූබව හේතුකොටගෙන
දෙවන 100-cycle process-sampling sample එකේ elapsed time `6007.8 ms`
(`60.078 ms` average) විය. මෙම වැඩි elapsed time එක CPU sampling overhead,
system load සහ distinct navigation scheduling හරහා පැවති අතර frame results
එකක් ලෙසන් නොවනු සඳහා separate CEF frame sample එක primary frame evidence
ලෙස සලකයි.

## 8.5 Repeated navigation memory

Actual CEF renderer තුළ 500 complete Login/Register cycles execute කළේය.

- JavaScript heap before: `10,000,000 bytes`
- JavaScript heap after: `10,000,000 bytes`
- Total JS heap after: `10,000,000 bytes`
- After `HeapProfiler.collectGarbage`: `10,000,000 bytes`

මෙම 500-cycle test එකේ DOM MutationObserver එක 1400 mutations count කළේ
100-cycle test එකේය: average `7 DOM mutations` per complete
Login → Register → Login cycle.

Concurrent 100-cycle process sample එකේ RSS:

| Process | Start RSS | End RSS | Measured change |
| --- | ---: | ---: | ---: |
| Browser | 251,060 KB | 251,060 KB | 0 KB |
| GPU | 154,080 KB | 166,892 KB | +12,812 KB |
| Renderer | 168,188 KB | 189,840 KB | +21,652 KB |

Measured JS heap stable වුවද, short 100-cycle window එකක renderer RSS
increase වීම allocation/Chromium cache effects හෝ leak early-life behavior
දක්වා තිබිය හැක. 500-cycle heap measurement එක leak proof නොවේ; වැඩි
durations සහ 1000+ cycles අවශ්‍ය වේ.

## 8.6 CEF process CPU

`SystemInfo.getProcessInfo` මගින් process classification confirmed විය:

| Process | PID |
| --- | ---: |
| Browser | 83996 |
| Renderer | 84118 |
| GPU | 84054 |
| Network Service | 84055 |
| Storage Service | 84061 |

10-second idle CPU-time sample:

| Process | Delta CPU time |
| --- | ---: |
| Browser | 0.070 sec |
| Renderer | 2.950 sec |
| GPU | 5.110 sec |
| Network Utility | 0 sec |
| Storage Utility | 0 sec |

4 logical CPU machine එකක් මත idle CPU-time deltas approximate percentages:

- Renderer: approximately 29.5% of one CPU
- GPU: approximately 51.1% of one CPU
- Browser: approximately 0.7% of one CPU
- Network/Storage: approximately 0%

Concurrent 100 navigation cycle `pidstat` average:

| Process | Average CPU |
| --- | ---: |
| Renderer | 88.42% |
| GPU | 34.13% |
| Browser | 2.20% |
| Network Utility | 0% |

Thus, this environment එකේ dominant observed runtime cost Renderer සහ GPU
processes තුළ තිබුණි. Login/Register navigation CPU spike එක React state
only නොව, CEF renderer compositing/GPU execution එකටද බලපානු ඇත.

## 8.7 React rendering and component updates

Actual CEF DOM MutationObserver evidence මගින් 100 cycles සඳහා
1400 mutations ලැබුණි. මෙය React component render count ලෙස සෘජුව දත නොහැක;
MutationObserver DOM nodes/attribute changes පමණක් ගණන් කරයි.

Source code පරීක්ෂාව මත Login/Register navigation එක React state update
එක්ක එකම `App` component render flow එකක් භාවිත කරන අතර Browser/Core
recreation නැත. Measured frame gaps stable වීමෙන් මෙම navigation sample එකේ
React long task/blocking issue පැහැදිලි නොවීය.

React Profiler component render count සහ commit timings මෙම environment එකේ
React DevTools hook enable නොවූ නිසා confirmed render-frequency evidence
තවම ප්‍රමාණවත් නොවේ.

## 8.8 Native C++ thread activity

- Browser startup snapshot එකේ Browser process `38` threads තිබුණි.
- Controlled startup snapshot එකේ Browser process startup CPU `54.2%` දක්වා
  ඉහළ ගිය අතර 14 seconds idle snapshot `7.1%` විය.
- CEF Browser thread profile එක 5-second/10-second multi-thread sample වශයෙන්
  සම්පූර්ණ `perf` call-stack capture කර නැත.
- Native C++ auth tasks TID_IO/SQLite/PBKDF2 thread activity direct profiler
  evidence ලෙස තවම ගොඩනඟා නැත.

Busy loop, thread leak, හෝ native deadlock සනාථ නොකෙරේ. Native work
main React/UI thread එකෙන් offload වී ඇති බව source confirmation ඇති අතර
runtime native thread CPU trace අවශ්‍ය වේ.

## 8.9 JavaScript-to-native bridge

Actual CEF 100 Login/Register UI cycles සඳහා native authentication submit
නැති නිසා:

- Native bridge call count: `0`
- CEF Browser/Render IPC authentication traffic: `0`

මෙම navigation loop එක React/CEF DOM/renderer-only workload එකක් වන අතර
bridge spike එක navigation root cause ලෙස තොරතුරු සපයන්නේ නැත.

## 8.10 SQLite and authentication execution

Actual CEF login/register submit measurement:

| Operation | UI round-trip elapsed |
| --- | ---: |
| Registration | 270.6 ms |
| Login | 218.4 ms |

Registration response:
`ගිණුම සාර්ථකව සෑදුවා. දැන් පිවිසෙන්න.`

Login response:
`ආයුබෝවන්! ඔබ සාර්ථකව පිවිසියා.`

මේ measurements UI submit-to-feedback total elapsed time වෙයි. SQLite
prepare/step, PBKDF2 derivation, IPC callback සහ rendering breakdowns
වෙනම profile කර නොමැති නිසා exact SQLite or PBKDF2 latency claim කළ නොහැක.

## 8.11 Rendering and GPU evidence

CEF log එකේ measured GPU issue:
`libva error: iHD_drv_video.so init failed`

දෙවන measurement එකේ CEF log:
`ContextResult::kTransientFailure: Failed to send GpuControl.CreateCommandBuffer.`

මේවා Intel VA-API/GPU command-buffer failure indicators වේ. 4-core
environment එකේ 500 navigation cycles වලින් පසු GPU process idle CPU-time
5.11 sec/10 sec සහ renderer 2.95 sec/10 sec ලෙස remained active විය.

Frame sample එකේ >25 ms frame gap නොමැති වුවත් GPU context failure හේතුවෙන්
software/compositing fallback possibility එකක් තහවුරු කළ යුතුය.
Definitive software/GPU fallback confirmation Chrome tracing/GPU-internals
වෙතින් තවම අවශ්‍ය වේ.

## 8.12 Identified bottlenecks

### Confirmed

1. CEF navigation workload එකේ GPU process CPU `34.13% average` සහ
   Renderer `88.42% average`.
2. GPU context transient failure සහ `iHD_drv_video.so` init failure
   telemetry recorded.
3. Repeated navigation process RSS increase: renderer `+21.652 MB`,
   GPU `+12.812 MB`, browser 0 change during 100-cycle sample.
4. JavaScript heap stable 10 MB across 500 cycles, එම 500-cycle evidence
   මගින් large heap growth leak සනාථ නොවේ.
5. Native authentication UI round-trip measured at `270.6 ms` registration
   සහ `218.4 ms` login.
6. Login/Register navigation native bridge calls zero confirmed.

### Estimated / further investigation required

1. Renderer/GPU sustained idle CPU හේතුව exact compositor/animation/paint
   loop tracing නැතිව නිර්ණය කළ නොහැක.
2. 21.652 MB renderer RSS increase allocator cache හෝ actual leak කියා
   definitive ලෙස තීරණය කළ නොහැක.
3. Native PBKDF2/SQLite exact breakdown unavailable.
4. React component commit render count unavailable.
5. Android, iOS, Windows runtime metrics unavailable.

## 8.13 Recommended optimization priorities

1. CEF GPU fallback/compositing: Chromium `chrome://gpu` equivalent trace,
   software/compositing disabled vs enabled comparison සහ transient context
   failure root cause analyze කරන්න.
2. 1000+ navigation cycles and 30-minute idle process RSS/CPU soak testing
   කරන්න. Renderer/GPU RSS trend leak confirmation සඳහා 3 independent runs
   අවශ්‍යයි.
3. React Profiler හෝ temporary read-only DevTools instrumentation එකෙන්
   commit counts, render durations සහ component update frequency measure කරන්න.
4. Native auth tracing: SQLite prepare/step, PBKDF2, IPC callback සහ response
   serialization breakdown timers එක් කරන්න.
5. CEF renderer process tracing (`Tracing.start`) capture කර
   login/register transition paints, compositing සහ animation frames identify
   කරන්න.
6. Linux GPU driver issue resolved/confirmed නොවන තෙක් hardware-dependent
   CEF/C++ changes source-side speculative optimization නොකරන්න.

# 9. Local Network File Sharing foundation

## 9.1 New shared files

- `core/include/DeUnicSharing.h` — nearby device, transfer item/progress
  සහ shared sharing API types define කරයි.
- `core/src/DeUnicSharing.cpp` — UDP discovery, stale-device removal,
  relative path validation, transfer manifest construction සහ SHA-256
  implementation contain කරයි.
- `core/tests/DeUnicSharingTest.cpp` — traversal rejection, manifest size
  සහ known SHA-256 value පරීක්ෂා කරයි.

## 9.2 Discovery workflow

Desktop LAN discovery UDP port `47777` මත broadcast සහ
`239.255.80.85` multicast device announcement ส่ง/send කරයි.
Announcement `DEUNIC1|deviceId|name|platform|transferPort` format එකක්
භාවිත කරයි. Stale devices තුලට 15 seconds timeout යොදන ලදි.
CEF native bridge `sharing_start` සහ `sharing_devices` operations expose
කරන අතර React 5 seconds interval එකක් හරහා nearby devices refresh කරයි.

Android bridge එකට sharing operation hooks එකතු කර ඇත. Android discovery
implementation සහ real transfer session තවම සම්පූර්ණ නොවූ නිසා Android
`sharing_devices` response එක සත්‍ය ලෙස empty device array එකක් ලබා දේ.
Android manifest permissions සඳහා internet, network state, Wi-Fi state,
හා multicast state permissions ඇත.

## 9.3 Security and transfer limits

Manifest path වල absolute path, `..`, hidden null characters සහ
4096-character limit අත්හදා බලන ලදි. Symlinks manifest එකට සලකන්නේ නැත.
Folder manifests හි empty folders, nested folders සහ regular files represent
විය හැකි අතර file SHA-256 streaming helper එක bounded 64 KB read buffer
භාවිත කරයි.

> **Known limitation:** මෙම checkpoint එකෙන් secure pairing, mutual TLS,
> incoming transfer authorization, TCP streaming transfer සහ resumable
> transfer sessions සම්පූර්ණ වී නැත. React transfer controls transfer protocol
> ready වන තෙක් fabricated progress හෝ success display නොකරයි.
> Incomplete feature එක production-ready ලෙස claim නොකළ යුතුයි.

## 9.4 Native bridge

React generic operation bridge එකට `requestNativeOperation(method, args)`
එකතු කර ඇත. CEF සහ Android `sharing_start`, `sharing_devices` සහ
`sharing_stop` validate කරන narrow commands ලෙස handle කරයි.
Authentication method/email/password validation CEF හා Android bridges වල
තවම දියුණුව පවතී.

## 9.5 UI responsibilities

`ui/src/App.tsx` login/register flow එකෙන් පසු:

- Nearby Devices: real CEF discovery results සහ manual IP input
- Send: file/folder selection, drag and drop, recipient selection
- Receive: incoming transfer panel
- Transfers: completed/active/failed transfer manager layout

UI heavy frameworks නොමැති plain React/CSS pattern එකම පවත්වයි.

## 9.6 Platform status

- Linux: CEF build success. UDP discovery compile සහ bridge integration success.
- Android: APK assemble, native/C++ build, install සහ launch success.
  Runtime device discovery/transfer still not implemented.
- Windows: source/CMake integration compile-ready, මෙම Linux environment
  එකෙන් MSVC executable build/runtime validate කළ නොහැක.
- iOS: implementation intentionally absent; shared C++ sharing types/path
  helpers future native adapter එකට reusable වේ.

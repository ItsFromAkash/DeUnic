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

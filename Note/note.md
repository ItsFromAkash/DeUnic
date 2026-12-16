# DeUnic Desktop CI: Windows build errors, fixes සහ GitHub Actions මාර්ගෝපදේශය

**දිනය:** 2026-12-15  
**Workflow:** [`.github/workflows/linux.yml`](../.github/workflows/linux.yml)  
**Workflow නම:** `Desktop CI`  
**Repository:** `ItsFromAkash/DeUnic`

## 1. කෙටි සාරාංශය

මෙම project එකේ desktop application එක Linux සහ Windows යන දෙකේම build කර පරීක්ෂා කරයි. GitHub Actions workflow එකේ නම `linux.yml` වුවත්, එහි `linux` සහ `windows` ලෙස වෙනම jobs දෙකක් තිබේ.

Windows build එකේදී එකිනෙකට වෙනස් ප්‍රධාන ගැටලු දෙකක් හඳුනාගන්නා ලදී:

1. **CMake path parsing error:** Windows path එකක `\a` කොටස CMake escape එකක් ලෙස කියවීම නිසා configure කිරීම නතර විය. `CEF_ROOT` එක `file(TO_CMAKE_PATH ...)` මගින් CMake-friendly path එකකට පරිවර්තනය කිරීමෙන් මෙය නිවැරදි කර ඇත.
2. **MSVC runtime mismatch:** CEF wrapper එක `/MT` භාවිතා කර build වූ අතර application object එක `/MD` භාවිතා කළ නිසා `LNK2038` ලැබුණි. Windows build එකේ CEF wrapper runtime එක `/MD` කරන `CEF_RUNTIME_LIBRARY_FLAG` සැකසුම එකතු කර ඇත.

Runtime mismatch fix එක `23d147c` (`Fix Windows CEF runtime mismatch`) commit එකෙන් `main` වෙත push කර ඇත. එම commit එක සඳහා නව `Desktop CI` run එක `49560547285` පරීක්ෂා කළ මොහොතේ `in_progress` තත්ත්වයේ තිබුණි. එබැවින් Windows runner එකේ අවසාන build ප්‍රතිඵලය මේ සටහන ලියන විට තහවුරු වී නැත. Linux core test එක සාර්ථක වීම Windows CEF build එක සාර්ථක බවට සාක්ෂියක් නොවේ.

## 2. CI සහ GitHub Actions අවශ්‍ය වන්නේ ඇයි?

CI (Continuous Integration) යනු code වෙනස්කම් repository එකට යවන සෑම අවස්ථාවකම ස්වයංක්‍රීයව build, test සහ lint කිරීමයි. මෙයින්:

- අලුත් වෙනසක් පැරණි build එකක් බිඳ දැමුවාද යන්න ඉක්මනින් දැනගත හැක.
- Linux සහ Windows වැනි වෙනස් operating systems වලට අදාල compile/configuration ගැටලු වෙන් වෙන්ව හඳුනාගත හැක.
- පුද්ගලික developer පරිගණකයක නොමැති toolchain හෝ dependencies ඇති පරිසරයකත් code එක පරීක්ෂා කළ හැක.
- Pull request එක merge කිරීමට පෙර නැවත නැවත භාවිතා කළ හැකි build/test ප්‍රතිඵලයක් ලබාගත හැක.

මෙම repository එකේ Linux CEF build එක Ubuntu runner එකකින්ද Windows CEF build එක Visual Studio 2022 සහ Windows SDK සහිත Windows runner එකකින්ද පරීක්ෂා වේ. Linux build එකෙන් Windows/MSVC linker හැසිරීම සම්පූර්ණයෙන් තහවුරු කළ නොහැක; ඒ නිසා Windows job එක වෙනම අවශ්‍ය වේ.

GitHub Actions එක source code එක ස්වයංක්‍රීයව හදාදෙන සේවාවක් නොවේ. Workflow YAML එකේ සඳහන් commands නිශ්චිත runner පරිසරයක ධාවනය කර, ඒවායේ exit status සහ logs පෙන්වන සේවාවකි.

## 3. Workflow එක ධාවනය වන ආකාරය

සාමාන්‍ය push එකකදී සිදුවන්නේ:

1. `push` event එකෙන් workflow එක ආරම්භ වේ.
2. GitHub, push කළ commit එක හඳුනාගෙන එහි code එක runner එකට ලබාදෙයි.
3. Linux සහ Windows jobs සඳහා වෙන වෙනම hosted runner පරිගණක දෙකක් සකස් කරයි. ඒවායේ filesystem සහ environment එකිනෙකට හුවමාරු නොවේ.
4. එක් එක් job එකේ steps අනුපිළිවෙළට ධාවනය වේ.
5. සාමාන්‍ය `run` command එකක් non-zero exit code එකක් ලබාදුන්නොත් එම job එකේ ඊළඟ steps නවතී; job එක failure ලෙස සලකුණු වේ.
6. සියලු steps අවසන් වූ පසු GitHub job/workflow status එක `success`, `failure` හෝ වෙනත් අවසන් තත්ත්වයකින් පෙන්වයි.
7. Hosted runner එක තාවකාලික බැවින් build files පසුව පවතින ස්ථිර storage එකක් ලෙස එය භාවිතා නොකළ යුතුය. මෙහි workflow එක artifacts upload කිරීමක්ද නොකරයි.

Linux සහ Windows jobs එකිනෙකට ස්වාධීන බැවින් එකක් fail වුණත් අනෙකේ log එක වෙනම පරීක්ෂා කළ හැක. Job එකක් තවත් job එකක build output එක මත රඳා නොපවතී.

## 4. සම්පූර්ණ workflow YAML එක

පහත YAML එක workflow ගොනුවේ අන්තර්ගතයයි:

```yaml
name: Desktop CI

on:
  push:
  pull_request:

permissions:
  contents: read

jobs:
  linux:
    runs-on: ubuntu-24.04
    steps:
      - name: Check out repository
        uses: actions/checkout@v4

      - name: Set up Node.js
        uses: actions/setup-node@v4
        with:
          node-version: 22
          cache: npm
          cache-dependency-path: ui/package-lock.json

      - name: Install Linux build dependencies
        run: |
          sudo apt-get update
          sudo apt-get install --yes \
            libasound2-dev \
            libatk-bridge2.0-dev \
            libatk1.0-dev \
            libatspi2.0-dev \
            libcups2-dev \
            libdrm-dev \
            libgbm-dev \
            libgtk-3-dev \
            libnss3-dev \
            libpango1.0-dev \
            libx11-xcb-dev \
            libxcb-dri3-dev \
            libxcb-shm0-dev \
            libxcb-xkb-dev \
            libxcomposite-dev \
            libxdamage-dev \
            libxext-dev \
            libxfixes-dev \
            libxkbcommon-dev \
            libxrandr-dev \
            libxrender-dev \
            libxss-dev \
            libxtst-dev \
            libsqlite3-dev \
            libssl-dev

      - name: Build Linux desktop application
        run: make build-linux

      - name: Run shared C++ core tests
        run: make test-core

      - name: Lint UI
        run: npm --prefix ui run lint

  windows:
    runs-on: windows-2022
    steps:
      - name: Check out repository
        uses: actions/checkout@v4

      - name: Set up Node.js
        uses: actions/setup-node@v4
        with:
          node-version: 22
          cache: npm
          cache-dependency-path: ui/package-lock.json

      - name: Set up vcpkg
        shell: pwsh
        run: |
          git clone --depth 1 https://github.com/microsoft/vcpkg.git "$env:RUNNER_TEMP\vcpkg"
          & "$env:RUNNER_TEMP\vcpkg\bootstrap-vcpkg.bat" -disableMetrics
          "VCPKG_ROOT=$env:RUNNER_TEMP\vcpkg" >> $env:GITHUB_ENV

      - name: Build Windows desktop application
        run: scripts\build_windows.bat --build-only
        shell: cmd

      - name: Run shared C++ core tests
        run: ctest --test-dir build\windows -C Release --output-on-failure
```

## 5. YAML කොටස් පැහැදිලි කිරීම

### Workflow නම, triggers සහ permissions

- `name: Desktop CI`: Actions පිටුවේ පෙන්වන workflow නම.
- `on: push:`: branch එකකට commit push කළ විට workflow එක ධාවනය කරයි.
- `on: pull_request:`: pull request එකක් සඳහා workflow එක ධාවනය කරයි.
- Branch filter එකක් දක්වා නැති නිසා branch නාමයකට විශේෂ සීමාවක් මෙහි නැත.
- `permissions: contents: read`: workflow token එකට repository contents කියවීමට පමණක් අවසර දෙයි. මෙම workflow එකට source code push කිරීමට write permission එකක් අවශ්‍ය නොවේ.
- `workflow_dispatch` trigger එකක් නැති නිසා Actions UI එකෙන් කැමති වේලාවක නව run එකක් ආරම්භ කිරීම workflow එකෙන් සපයා නැත. නව push එකක් හෝ pull request event එකක් මගින් නව run එකක් ආරම්භ කළ හැක. පැරණි run එකේ **Re-run jobs** තේරීම එම පැරණි commit එකම නැවත භාවිතා කරයි.

### `linux` job එක

- `runs-on: ubuntu-24.04`: GitHub-hosted Ubuntu 24.04 runner එකක් ලබාගනී.
- `actions/checkout@v4`: workflow එක ආරම්භ කළ commit එක runner එකට checkout කරයි.
- `actions/setup-node@v4`: Node.js 22 සකස් කරයි. `ui/package-lock.json` මත පදනම් npm cache එකක් භාවිතා කරයි. Cache miss එකක් තනිවම build failure එකක් නොවේ.
- `Install Linux build dependencies`: CEF/GTK desktop app එකට සහ SQLite/OpenSSL සඳහා අවශ්‍ය Linux development packages ස්ථාපනය කරයි.
- `make build-linux`: [Makefile](../Makefile) හි target එකෙන් [scripts/build_linux.sh](../scripts/build_linux.sh) ධාවනය කරයි. Script එක:
  - Linux CEF headers නොමැති නම් `scripts/download_cef.py linux` ධාවනය කරයි.
  - `ui/node_modules` නොමැති නම් `npm ci` ධාවනය කරයි.
  - `npm --prefix ui run build` මගින් UI bundle එක සාදයි.
  - `DEUNIC_BUILD_LINUX=ON` යොදා CMake configure කර Linux desktop app එක build කරයි.
  - `--build-only` නිසා CI හි GUI app එක launch කරන්නේ නැත.
- `make test-core`: shared C++ core එක configure/build කර `ctest` මගින් tests ධාවනය කරයි.
- `npm --prefix ui run lint`: `ui/package.json` හි lint script එක ධාවනය කරයි.

### `windows` job එක

- `runs-on: windows-2022`: Visual Studio 2022 සහ Windows SDK සහිත Windows runner එකක් ලබාගනී.
- Node.js step එක UI build එකට Node.js 22 සකස් කර npm cache එක භාවිතා කරයි.
- `Set up vcpkg` PowerShell step එක:
  1. Microsoft vcpkg repository එක runner හි තාවකාලික directory එකට clone කරයි.
  2. `bootstrap-vcpkg.bat` මගින් vcpkg executable එක සකස් කරයි.
  3. `VCPKG_ROOT` අගය `GITHUB_ENV` වෙත ලියයි. GitHub Actions එය ඊළඟ steps සඳහා environment variable එකක් කරයි.
- [vcpkg.json](../vcpkg.json) මගින් `openssl` සහ `sqlite3` packages ඉල්ලයි. Windows build script එක vcpkg CMake toolchain එක භාවිතා කර ඒවා ලබාගනී.
- `scripts\build_windows.bat --build-only`:
  - Windows CEF headers නොමැති නම් Windows CEF package එක ලබාගනී.
  - UI packages ස්ථාපනය කර UI bundle එක build කරයි.
  - `VCPKG_ROOT` නොමැති නම් පැහැදිලි error එකක් සමඟ නවතී.
  - Visual Studio x64 generator, vcpkg toolchain සහ `DEUNIC_BUILD_WINDOWS=ON` යොදා CMake configure කරයි.
  - `cmake --build ... --config Release` මගින් Release app එක build කරයි.
  - `--build-only` නිසා Windows GUI app එක launch නොකරයි.
- අවසාන step එක Release configuration එකේ shared C++ tests ධාවනය කරයි.

## 6. Windows build එකේ හඳුනාගත් errors

### Error 1: CMake Windows path එකේ `\a` escape එක

පැරණි Windows run එකේ CMake configure අවස්ථාවේ මෙවැනි error එකක් ලැබුණි:

```text
CMake Error at third_party/cef/cmake/cef_macros.cmake:329 (set_target_properties)
when parsing string
  D:\a\DeUnic\DeUnic\third_party\cef/Release/libcef.lib
Invalid character escape '\a'.
```

Debug CEF library path එකටත් ඒ හා සමාන error එකක් ඇති විය. මෙය C++ compilation හෝ linking error එකක් නොවේ; CMake build files සාදන configure පියවරේදීම නතර විය.

#### හේතුව

Windows path එකේ separator එක `\` වේ. CMake string එකක් ඇතුළත backslash එක escape character එකක් ලෙසත් අර්ථ දැක්විය හැක. CEF CMake code එක `CEF_ROOT` එකට `/Release/libcef.lib` එකතු කළ විට:

```text
D:\a\DeUnic\DeUnic\third_party\cef/Release/libcef.lib
```

වැනි mixed-separator path එකක් ලැබුණි. එහි `\a` කොටස CMake විසින් වලංගු escape එකක් ලෙස පිළිගත්තේ නැත.

#### Fix එක

Root [CMakeLists.txt](../CMakeLists.txt) තුළ `CEF_ROOT` පරීක්ෂා කිරීමට පෙර:

```cmake
file(TO_CMAKE_PATH "${CEF_ROOT}" CEF_ROOT)
```

එකතු කර ඇත. මෙය Windows path එක CMake භාවිතයට සුදුසු forward-slash ආකාරයට පරිවර්තනය කරයි; උදාහරණයක් ලෙස `D:/a/DeUnic/...`. එවිට `\a` වැනි escape ලෙස වැරදිව කියවිය හැකි කොටස ඉවත් වේ.

### Error 2: MSVC `RuntimeLibrary` mismatch (`LNK2038`)

පසුව Windows build එක `deunic.exe` link කරන විට මෙවැනි error එකක් වාර්තා විය:

```text
error LNK2038: mismatch detected for 'RuntimeLibrary':
value 'MT_StaticRelease' doesn't match value
'MD_DynamicRelease' in DeUnicCefApp.obj
```

මෙය Windows infrastructure එකේ අස්ථිරතාවක් නොව, එකම executable එකට සම්බන්ධ C++ object/library කිහිපයක් runtime library වර්ග දෙකකින් build කර තිබීම නිසා ඇති configuration/linker error එකකි.

#### `/MT` සහ `/MD` යන්නෙන් අදහස් වන්නේ කුමක්ද?

- `/MT` (Release) යනු MSVC C runtime එක statically link කරන සැකසුමයි. Linker metadata එකේ එය `MT_StaticRelease` ලෙස දිස් වේ.
- `/MD` (Release) යනු MSVC C runtime එක dynamically link කරන සැකසුමයි. Linker metadata එකේ එය `MD_DynamicRelease` ලෙස දිස් වේ.
- Debug builds වල සමාන ආකාරයෙන් `/MTd` සහ `/MDd` යෙදේ.

එක් executable එකට link කරන C++ object සහ static library ගොනු එකිනෙකට ගැළපෙන runtime library එකකින් build වී තිබිය යුතුය. මෙහි `DeUnicCefApp.obj` `/MD` ලෙස තිබූ අතර CEF wrapper `/MT` ලෙස build වීම නිසා linker එක `LNK2038` නිකුත් කළේය.

#### හේතුව

CEF හි Windows CMake සැකසුම තුළ `CEF_RUNTIME_LIBRARY_FLAG` හි පෙරනිමි අගය `/MT` විය. CEF wrapper එක build කිරීමේදී එම flag එක භාවිතා වේ. මෙම project එකේ application එක සහ Windows vcpkg dependencies `/MD` runtime එක භාවිතා කළේය. එබැවින් CEF wrapper සහ application හි `RuntimeLibrary` metadata එකිනෙකට නොගැළපුණි.

#### Fix එක

Root [CMakeLists.txt](../CMakeLists.txt) තුළ `find_package(CEF REQUIRED)` කිරීමට පෙර Windows build සඳහා:

```cmake
if(DEUNIC_BUILD_WINDOWS)
    set(CEF_RUNTIME_LIBRARY_FLAG "/MD" CACHE STRING
        "MSVC runtime library used by the CEF wrapper" FORCE)
endif()
```

එකතු කර ඇත. CEF CMake configuration එක `CEF_RUNTIME_LIBRARY_FLAG` අගය කියවා wrapper එකට `/MD` compile flag යොදයි. මෙය application object එක සහ CEF wrapper එක Release build වල එකම dynamic runtime family එක භාවිතා කිරීමට සකසයි. `FORCE` භාවිතා කරන්නේ පෙර CMake cache එකක `/MT` තිබුණත් මෙම project එකේ Windows configuration එකේ අගය `/MD` ලෙස යාවත්කාලීන වන බව සහතික කිරීමටය.

මෙම fix එක linker mismatch එකේ මූලික හේතුවටම යොමු වේ. `/NODEFAULTLIB`, `/FORCE:MULTIPLE` වැනි linker suppression flags භාවිතා කර warning/error එක සඟවා නැත. වාර්තා වූ `LNK2038` එක runtime mismatch එකකි; duplicate symbol error එකක් නොවේ. Duplicate symbols යනුවෙන් වෙනම error එකක් log එකේ පෙන්වා නැති නිසා ඒවා ඉවත් කිරීමට අදාළ code වෙනසක් කර නැත.

### වෙනත් warning/cache messages

පෙර run එකේ පහත messages ද පෙනී තිබුණි. ඒ run එකේ ඒවා Windows linker failure එකේ හේතුව නොවීය:

- **`npm cache is not found`**: fresh runner එකේ cache එකක් නොතිබූ බව පමණි. Cache miss එකක්; npm install/build එක වෙනම සාර්ථක විය හැක.
- **vcpkg CMake version download message**: vcpkg අවශ්‍ය CMake version එක සොයාගැනීමට හෝ ලබාගැනීමට උත්සාහ කරන තොරතුරු/පණිවිඩයක් විය හැක. එය පසුව build එක සාර්ථකව ඉදිරියට ගියේ නම් අවසාන failure එක නොවේ.
- **Node deprecation warnings**: dependency එකක් පැරණි API එකක් භාවිතා කරන බව දක්වයි. Warning එකක් පමණක් නිසා job එක fail වන්නේ නැත; ඒ step එකේ exit code සහ පසුව ඇති පළමු error එක බලන්න.

සෑම run එකකම warnings එකම බව සහතික නැත. අලුත් run එකක් විශ්ලේෂණය කරන විට එහිම logs පරීක්ෂා කළ යුතුය.

## 7. Fix එක push කිරීම සහ CI තත්ත්වය

Runtime fix එක පහත commit එකෙන් push කර ඇත:

```text
23d147c Fix Windows CEF runtime mismatch
```

මෙම push එකෙන් `push` trigger එක ක්‍රියාත්මක වී පහත `Desktop CI` run එක ආරම්භ විය:

- Run ID: `49560547285`
- Commit: `23d147c59fbbeb90a79fe3c6bb775703b143fd0b`
- පරීක්ෂා කළ විට තත්ත්වය: `in_progress`
- Run: <https://github.com/ItsFromAkash/DeUnic/actions/runs/49560547285>

පෙර run එකක් එහි commit SHA එකෙන් පරීක්ෂා කළ හැක. Run ID `49552566962` එක commit `23806228...` සඳහා failure ලෙස අවසන් වී තිබුණි; එය runtime fix commit එකට පෙර run එකයි. නව commit එකේ Windows job එක සාර්ථකදැයි එහිම run එක අවසන් වූ පසු තහවුරු කළ යුතුය.

**සටහන:** `make test-core` මගින් Linux පරිසරයේ shared C++ core test එක සාර්ථක වීම වැදගත් validation එකකි. නමුත් එය MSVC, Windows CEF wrapper හෝ Windows linker එක ධාවනය නොකරන නිසා Windows build එක සාර්ථක බව තනිව තහවුරු නොකරයි.

## 8. Actions log එකක් කියවන ක්‍රමය

1. GitHub repository එකේ **Actions** tab එක විවෘත කරන්න.
2. `Desktop CI` workflow එකෙන් අදාළ run එක තෝරන්න.
3. Run එකේ commit SHA එක නිවැරදි fix commit එකට ගැළපෙනවාද බලන්න. පැරණි SHA එකක් නම් අලුත් code එක එම run එකට ඇතුළත් වී නැත.
4. `linux` හෝ `windows` job එක විවෘත කර fail වූ step එක සොයන්න.
5. Step log එකේ **පළමු සැබෑ error** එක කියවන්න. අවසානයේ ඇති `Process completed with exit code 1` සාමාන්‍යයෙන් command එක අසාර්ථක වූ බව පමණක් කියයි; මුල් හේතුව එය නොවේ.
6. Configure error එකක් නම් CMake output සහ CMake call stack බලන්න. Compile/link error එකක් නම් compiler/linker error ID, object/library නාම සහ configuration (`Debug`/`Release`) සටහන් කරන්න.
7. Linux සහ Windows jobs දෙකම වෙන වෙනම බලන්න. එක් job එකේ සාර්ථකත්වය අනෙක් job එකේ ප්‍රතිඵලය තීරණය නොකරයි.

පැරණි run එකකට **Re-run jobs** කිරීමෙන් එම run එකේ commit එකම නැවත ධාවනය වේ. අලුත් fix එක පරීක්ෂා කිරීමට fix අඩංගු commit එක push කර ඇති බවත්, run එකේ SHA එක එයට ගැළපෙන බවත් තහවුරු කරන්න.

## 9. Local validation commands

### Linux

Linux desktop build:

```bash
make build-linux
```

Shared C++ core tests:

```bash
make test-core
```

UI lint:

```bash
npm --prefix ui run lint
```

### Windows

Windows Developer Command Prompt හෝ Windows runner එකක:

```bat
scripts\build_windows.bat --build-only
ctest --test-dir build\windows -C Release --output-on-failure
```

Build script එකට පෙර `VCPKG_ROOT` එක installed vcpkg directory එකට යොමු විය යුතුය. CI තුළ `Set up vcpkg` step එක එය සකස් කරයි. `--build-only` විකල්පය build කිරීමෙන් පසු GUI application එක launch කිරීම වළක්වයි.

## 10. නිගමනය

මෙහි හඳුනාගත් ප්‍රධාන ගැටලු දෙකේ මූලයන් වෙනස්ය: පළමුවැන්න CMake වෙත දුන් Windows path එක parse කිරීමේ ගැටලුවකි; දෙවැන්න MSVC object files අතර `/MT` සහ `/MD` runtime mismatch එකකි. ඒවා එකම error එකක් ලෙස නොසලකා, log එකේ පළමු failure එක අනුව වෙන වෙනම නිවැරදි කර ඇත.

Windows path එක CMake භාවිතයට ගැළපෙන ලෙස normalize කර ඇති අතර Windows CEF wrapper එකට `/MD` runtime එක සකසා ඇත. Runtime fix එක push කළ පසු ඒ සඳහා `Desktop CI` run එක ආරම්භ විය. එහෙත් run එක තවම ක්‍රියාත්මක වන විට Windows job එක සාර්ථක යැයි තීරණය කළ නොහැක. අවසාන තහවුරු කිරීම ලැබෙන්නේ `23d147c` commit එකේ Windows job එක සාර්ථකව අවසන් වූ පසුව පමණි.

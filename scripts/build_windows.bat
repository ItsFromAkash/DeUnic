@echo off
setlocal
cd /d "%~dp0.."

if not "%~1"=="" if /I not "%~1"=="--build-only" (
  echo Usage: %~nx0 [--build-only] 1>&2
  exit /b 2
)

if not exist "third_party\cef\include\cef_app.h" (
  py scripts\download_cef.py windows
  if errorlevel 1 exit /b %errorlevel%
)
if not exist "ui\node_modules" (
  call npm --prefix ui ci
  if errorlevel 1 exit /b %errorlevel%
)
call npm --prefix ui run build
if errorlevel 1 exit /b %errorlevel%
if "%VCPKG_ROOT%"=="" (
  echo Set VCPKG_ROOT to an installed vcpkg checkout for SQLite and OpenSSL.
  exit /b 1
)
cmake -S . -B build\windows -A x64 ^
  -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" ^
  -DDEUNIC_BUILD_WINDOWS=ON -DCEF_ROOT="%CD%\third_party\cef"
if errorlevel 1 exit /b %errorlevel%
cmake --build build\windows --config Release --parallel
if errorlevel 1 exit /b %errorlevel%
if /I "%~1"=="--build-only" exit /b 0
start "" build\windows\Release\deunic.exe

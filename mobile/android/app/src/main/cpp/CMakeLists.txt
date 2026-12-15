cmake_minimum_required(VERSION 3.22)
project(deunic_android LANGUAGES C CXX)

include(ExternalProject)

set(DEUNIC_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../")

# --- OpenSSL for Android (built from the pinned upstream tarball) ---
if(DEFINED CMAKE_ANDROID_ARCH_ABI AND CMAKE_ANDROID_ARCH_ABI STREQUAL "armeabi-v7a")
    set(OPENSSL_ANDROID_TARGET "android-arm")
elseif(DEFINED CMAKE_ANDROID_ARCH_ABI AND CMAKE_ANDROID_ARCH_ABI STREQUAL "x86_64")
    set(OPENSSL_ANDROID_TARGET "android-x86_64")
elseif(DEFINED CMAKE_ANDROID_ARCH_ABI AND CMAKE_ANDROID_ARCH_ABI STREQUAL "x86")
    set(OPENSSL_ANDROID_TARGET "android-x86")
else()
    set(OPENSSL_ANDROID_TARGET "android-arm64")
endif()

set(OPENSSL_VERSION "3.0.13")
set(OPENSSL_INSTALL_DIR "${CMAKE_CURRENT_BINARY_DIR}/openssl-install")
set(OPENSSL_SRC_DIR "${CMAKE_CURRENT_BINARY_DIR}/openssl-src")

find_program(MAKE_EXECUTABLE NAMES make gmake REQUIRED)
file(MAKE_DIRECTORY "${OPENSSL_INSTALL_DIR}/include" "${OPENSSL_INSTALL_DIR}/lib")

file(GLOB _ndk_clang_candidates "${ANDROID_NDK}/toolchains/llvm/prebuilt/*/bin/clang")
if(NOT _ndk_clang_candidates)
    message(FATAL_ERROR "NDK clang not found under ${ANDROID_NDK}/toolchains/llvm/prebuilt")
endif()
list(GET _ndk_clang_candidates 0 _ndk_clang)
get_filename_component(NDK_CLANG_BIN_DIR "${_ndk_clang}" DIRECTORY)
set(OPENSSL_ENV_PATH "${NDK_CLANG_BIN_DIR}:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin")

ExternalProject_Add(openssl_android
    URL "https://www.openssl.org/source/openssl-${OPENSSL_VERSION}.tar.gz"
    URL_HASH SHA256=88525753f79d3bec27d2fa7c66aa0b92b3aa9498dafd93d7cfa4b3780cdae313
    SOURCE_DIR "${OPENSSL_SRC_DIR}"
    PREFIX "${CMAKE_CURRENT_BINARY_DIR}/openssl-prefix"
    CONFIGURE_COMMAND
        ${CMAKE_COMMAND} -E env ANDROID_NDK_ROOT=${ANDROID_NDK} PATH=${OPENSSL_ENV_PATH}
        ./Configure ${OPENSSL_ANDROID_TARGET}
            no-shared no-tests no-asm -D__ANDROID_API__=26
            --prefix=${OPENSSL_INSTALL_DIR} --openssldir=${OPENSSL_INSTALL_DIR}/ssl
    BUILD_COMMAND
        ${CMAKE_COMMAND} -E env ANDROID_NDK_ROOT=${ANDROID_NDK} PATH=${OPENSSL_ENV_PATH}
        ${MAKE_EXECUTABLE} -j4 build_sw
    INSTALL_COMMAND
        ${CMAKE_COMMAND} -E env ANDROID_NDK_ROOT=${ANDROID_NDK} PATH=${OPENSSL_ENV_PATH}
        ${MAKE_EXECUTABLE} install_sw
    BUILD_BYPRODUCTS
        "${OPENSSL_INSTALL_DIR}/lib/libssl.a"
        "${OPENSSL_INSTALL_DIR}/lib/libcrypto.a"
    BUILD_IN_SOURCE 1
    TEST_COMMAND ""
)

add_library(OpenSSL::Crypto STATIC IMPORTED GLOBAL)
set_target_properties(OpenSSL::Crypto PROPERTIES
    IMPORTED_LOCATION "${OPENSSL_INSTALL_DIR}/lib/libcrypto.a"
    INTERFACE_INCLUDE_DIRECTORIES "${OPENSSL_INSTALL_DIR}/include")
add_dependencies(OpenSSL::Crypto openssl_android)

add_library(OpenSSL::SSL STATIC IMPORTED GLOBAL)
set_target_properties(OpenSSL::SSL PROPERTIES
    IMPORTED_LOCATION "${OPENSSL_INSTALL_DIR}/lib/libssl.a"
    INTERFACE_INCLUDE_DIRECTORIES "${OPENSSL_INSTALL_DIR}/include"
    INTERFACE_LINK_LIBRARIES OpenSSL::Crypto)
add_dependencies(OpenSSL::SSL openssl_android)

add_subdirectory("${DEUNIC_ROOT}/core" "${CMAKE_CURRENT_BINARY_DIR}/deunic_core")

add_library(deunic_native SHARED
    jni_bridge.cpp
    android_repository.cpp
    android_password_hasher.cpp
)
target_include_directories(deunic_native PRIVATE
    "${DEUNIC_ROOT}/core/include"
)

set(SQLITE_SOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/sqlite")
if(NOT EXISTS "${SQLITE_SOURCE_DIR}/sqlite-amalgamation-3490100/sqlite3.c")
    file(MAKE_DIRECTORY "${SQLITE_SOURCE_DIR}")
    set(SQLITE_ARCHIVE "${SQLITE_SOURCE_DIR}/sqlite-amalgamation.zip")
    file(DOWNLOAD
        "https://www.sqlite.org/2025/sqlite-amalgamation-3490100.zip"
        "${SQLITE_ARCHIVE}"
        EXPECTED_HASH SHA256=6cebd1d8403fc58c30e93939b246f3e6e58d0765a5cd50546f16c00fd805d2c3
        TLS_VERIFY ON
        STATUS SQLITE_DOWNLOAD_STATUS
        SHOW_PROGRESS
    )
    list(GET SQLITE_DOWNLOAD_STATUS 0 SQLITE_DOWNLOAD_CODE)
    if(NOT SQLITE_DOWNLOAD_CODE EQUAL 0)
        list(GET SQLITE_DOWNLOAD_STATUS 1 SQLITE_DOWNLOAD_ERROR)
        message(FATAL_ERROR "Could not download SQLite amalgamation: ${SQLITE_DOWNLOAD_ERROR}")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${SQLITE_ARCHIVE}" DESTINATION "${SQLITE_SOURCE_DIR}")
endif()

target_sources(deunic_native PRIVATE
    "${SQLITE_SOURCE_DIR}/sqlite-amalgamation-3490100/sqlite3.c"
)
target_include_directories(deunic_native PRIVATE
    "${SQLITE_SOURCE_DIR}/sqlite-amalgamation-3490100"
)
find_library(ANDROID_LOG log REQUIRED)
target_link_libraries(deunic_native PRIVATE deunic_core ${ANDROID_LOG})
target_compile_features(deunic_native PRIVATE cxx_std_20)

cmake_minimum_required(VERSION 3.22)
project(deunic_android LANGUAGES C CXX)

set(DEUNIC_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../")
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

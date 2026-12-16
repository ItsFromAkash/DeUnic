cmake_minimum_required(VERSION 3.24)
project(DeUnic VERSION 0.1.0 LANGUAGES C CXX)

include(CTest)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

add_subdirectory(core)

option(DEUNIC_BUILD_LINUX "Build the Linux CEF desktop application" OFF)
option(DEUNIC_BUILD_WINDOWS "Build the Windows CEF desktop application" OFF)

if(DEUNIC_BUILD_LINUX OR DEUNIC_BUILD_WINDOWS)
    if(NOT DEFINED CEF_ROOT)
        set(CEF_ROOT "${CMAKE_SOURCE_DIR}/third_party/cef" CACHE PATH "CEF SDK directory")
    endif()
    file(TO_CMAKE_PATH "${CEF_ROOT}" CEF_ROOT)
    if(NOT EXISTS "${CEF_ROOT}/include/cef_app.h")
        message(FATAL_ERROR "CEF SDK missing at ${CEF_ROOT}. Run scripts/download_cef.py linux or scripts/download_cef.py windows.")
    endif()
    if(NOT EXISTS "${CEF_ROOT}/libcef_dll/CMakeLists.txt")
        message(FATAL_ERROR "This CEF distribution must include libcef_dll.")
    endif()

    list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
    if(DEUNIC_BUILD_WINDOWS)
        set(CEF_RUNTIME_LIBRARY_FLAG "/MD" CACHE STRING
            "MSVC runtime library used by the CEF wrapper" FORCE)
    endif()
    find_package(CEF REQUIRED)

    find_package(SQLite3 REQUIRED)
    find_package(OpenSSL REQUIRED COMPONENTS Crypto)
    add_subdirectory("${CEF_LIBCEF_DLL_WRAPPER_PATH}" "${CMAKE_BINARY_DIR}/cef_wrapper")
    ADD_LOGICAL_TARGET(cef_lib "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")

    set(DEUNIC_DESKTOP_SOURCES
        desktop/src/DeUnicCefApp.cpp
        desktop/src/DesktopStorage.cpp
        desktop/src/FileDialog.cpp
    )
    if(DEUNIC_BUILD_LINUX)
        if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
            message(FATAL_ERROR "DEUNIC_BUILD_LINUX requires Linux.")
        endif()
        list(APPEND DEUNIC_DESKTOP_SOURCES desktop/src/main_linux.cpp)
        add_executable(deunic ${DEUNIC_DESKTOP_SOURCES})
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
        target_include_directories(deunic PRIVATE ${GTK3_INCLUDE_DIRS})
        target_link_libraries(deunic PRIVATE ${GTK3_LIBRARIES})
        target_link_libraries(deunic PRIVATE deunic_core libcef_dll_wrapper cef_lib
            ${CEF_STANDARD_LIBS} SQLite::SQLite3 OpenSSL::Crypto)
        set_target_properties(deunic PROPERTIES
            BUILD_RPATH "$ORIGIN"
            INSTALL_RPATH "$ORIGIN")
        add_custom_command(TARGET deunic POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${CMAKE_SOURCE_DIR}/assets/icons/desktop/linux/hicolor/512x512/apps/unic.png"
                "$<TARGET_FILE_DIR:deunic>/unic.png"
            VERBATIM)
        install(TARGETS deunic RUNTIME DESTINATION bin)
        install(FILES "${CMAKE_SOURCE_DIR}/assets/icons/desktop/linux/hicolor/512x512/apps/unic.png"
            DESTINATION bin RENAME unic.png)
        foreach(icon_size 16x16 22x22 24x24 32x32 48x48 64x64 128x128 256x256 512x512)
            install(FILES "${CMAKE_SOURCE_DIR}/assets/icons/desktop/linux/hicolor/${icon_size}/apps/unic.png"
                DESTINATION share/icons/hicolor/${icon_size}/apps RENAME deunic.png)
        endforeach()
        install(FILES "${CMAKE_SOURCE_DIR}/assets/icons/desktop/linux/hicolor/scalable/apps/unic.svg"
            DESTINATION share/icons/hicolor/scalable/apps RENAME deunic.svg)
        install(FILES "${CMAKE_SOURCE_DIR}/desktop/deunic.desktop"
            DESTINATION share/applications)
        foreach(cef_file IN LISTS CEF_BINARY_FILES)
            install(FILES "${CEF_BINARY_DIR}/${cef_file}" OPTIONAL DESTINATION bin)
        endforeach()
        foreach(cef_file IN LISTS CEF_RESOURCE_FILES)
            if(NOT cef_file STREQUAL "locales")
                install(FILES "${CEF_RESOURCE_DIR}/${cef_file}" OPTIONAL DESTINATION bin)
            endif()
        endforeach()
        install(DIRECTORY "${CEF_RESOURCE_DIR}/locales/" OPTIONAL DESTINATION bin)
        install(DIRECTORY "${CMAKE_SOURCE_DIR}/ui/dist/" DESTINATION bin/ui)
    endif()

    if(DEUNIC_BUILD_WINDOWS)
        if(NOT CMAKE_SYSTEM_NAME STREQUAL "Windows")
            message(FATAL_ERROR "DEUNIC_BUILD_WINDOWS requires Windows.")
        endif()
        list(APPEND DEUNIC_DESKTOP_SOURCES desktop/src/main_win.cpp desktop/deunic.rc)
        add_executable(deunic WIN32 ${DEUNIC_DESKTOP_SOURCES})
        target_link_libraries(deunic PRIVATE deunic_core libcef_dll_wrapper cef_lib
            ${CEF_STANDARD_LIBS} SQLite::SQLite3 OpenSSL::Crypto ole32 shell32 uuid)
        install(TARGETS deunic RUNTIME DESTINATION bin)
        foreach(cef_file IN LISTS CEF_BINARY_FILES)
            install(FILES "${CEF_BINARY_DIR}/${cef_file}" OPTIONAL DESTINATION bin)
        endforeach()
        foreach(cef_file IN LISTS CEF_RESOURCE_FILES)
            if(NOT cef_file STREQUAL "locales")
                install(FILES "${CEF_RESOURCE_DIR}/${cef_file}" OPTIONAL DESTINATION bin)
            endif()
        endforeach()
        install(DIRECTORY "${CEF_RESOURCE_DIR}/locales/" OPTIONAL DESTINATION bin)
        install(DIRECTORY "${CMAKE_SOURCE_DIR}/ui/dist/" DESTINATION bin/ui)
    endif()

    target_include_directories(deunic PRIVATE
        desktop/include
        "${CEF_INCLUDE_PATH}"
        "${CEF_INCLUDE_PATH}/include"
        "${CEF_INCLUDE_PATH}/include/wrapper"
        "${CEF_INCLUDE_PATH}/include/views"
    )
    target_compile_definitions(deunic PRIVATE ${CEF_COMPILER_DEFINES})
    target_compile_definitions(deunic PRIVATE
        UNIC_UI_INDEX="$<TARGET_FILE_DIR:deunic>/ui/index.html"
        UNIC_CEF_RESOURCES_DIR="$<TARGET_FILE_DIR:deunic>")
    COPY_FILES(deunic "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "$<TARGET_FILE_DIR:deunic>")
    COPY_FILES(deunic "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "$<TARGET_FILE_DIR:deunic>")
    add_custom_target(deunic_ui_assets
        COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${CMAKE_SOURCE_DIR}/ui/dist"
            "$<TARGET_FILE_DIR:deunic>/ui"
        VERBATIM)
    add_dependencies(deunic deunic_ui_assets)
endif()

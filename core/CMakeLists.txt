if(NOT TARGET OpenSSL::SSL)
    find_package(OpenSSL REQUIRED COMPONENTS SSL Crypto)
endif()

add_library(deunic_core STATIC
    src/DeUnicCore.cpp
    src/DeUnicSharing.cpp
    src/DeUnicTransfer.cpp
)
target_include_directories(deunic_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(deunic_core PUBLIC cxx_std_20)
target_link_libraries(deunic_core PUBLIC OpenSSL::SSL OpenSSL::Crypto)
if(WIN32)
    target_link_libraries(deunic_core PRIVATE iphlpapi)
endif()

if(BUILD_TESTING)
    add_executable(deunic_core_test tests/DeUnicCoreTest.cpp)
    target_link_libraries(deunic_core_test PRIVATE deunic_core)
    add_test(NAME deunic_core_test COMMAND deunic_core_test)

    add_executable(deunic_sharing_test tests/DeUnicSharingTest.cpp)
    target_link_libraries(deunic_sharing_test PRIVATE deunic_core)
    add_test(NAME deunic_sharing_test COMMAND deunic_sharing_test)

    add_executable(deunic_transfer_test tests/DeUnicTransferTest.cpp)
    target_link_libraries(deunic_transfer_test PRIVATE deunic_core)
    add_test(NAME deunic_transfer_test COMMAND deunic_transfer_test)

    add_executable(deunic_lan_peer tests/DeUnicLanPeer.cpp)
    target_link_libraries(deunic_lan_peer PRIVATE deunic_core)
endif()

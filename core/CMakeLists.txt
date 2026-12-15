add_library(deunic_core STATIC src/DeUnicCore.cpp)
target_include_directories(deunic_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(deunic_core PUBLIC cxx_std_20)

if(BUILD_TESTING)
    add_executable(deunic_core_test tests/DeUnicCoreTest.cpp)
    target_link_libraries(deunic_core_test PRIVATE deunic_core)
    add_test(NAME deunic_core_test COMMAND deunic_core_test)
endif()

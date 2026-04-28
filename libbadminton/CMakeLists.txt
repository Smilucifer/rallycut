cmake_minimum_required(VERSION 3.20)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

# ── Dependencies (vcpkg) ──
find_package(nlohmann_json CONFIG REQUIRED)
find_package(httplib CONFIG REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core)

# ── Library ──
add_library(badminton SHARED
    src/badminton.cpp
    src/c_api.cpp
    src/json_serializer.cpp
    src/ipc/python_worker.cpp
    src/orchestrator.cpp
    src/http_server.cpp
)

target_include_directories(badminton
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(badminton
    PUBLIC
        nlohmann_json::nlohmann_json
        httplib::httplib
        Qt6::Core
)

# ── C FFI export macro ──
target_compile_definitions(badminton PRIVATE BADMINTON_EXPORT)
if (MSVC)
    target_compile_options(badminton PRIVATE /utf-8)
endif()

# ── Tests ──
option(BUILD_TESTS "Build unit tests" ON)
if(BUILD_TESTS)
    enable_testing()
    add_executable(test_json tests/test_json.cpp)
    target_link_libraries(test_json PRIVATE badminton)
    if (MSVC)
        target_compile_options(test_json PRIVATE /utf-8)
    endif()
    add_test(NAME test_json COMMAND test_json)
endif()

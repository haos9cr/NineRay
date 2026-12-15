cmake_minimum_required(VERSION 3.16)
project(NineRay LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(NineRay WIN32
    src/main.cpp
    src/platform.cpp
    src/sysproxy.cpp
    src/unzip.cpp
    src/tester.cpp
    src/links.cpp
    src/rules.cpp
    src/xrayconf.cpp
    src/singconf.cpp
    src/core.cpp
    res/app.rc
)

target_compile_definitions(NineRay PRIVATE UNICODE _UNICODE NOMINMAX)

target_link_libraries(NineRay PRIVATE
    d2d1 dwrite dwmapi iphlpapi winhttp wininet oleaut32 ws2_32 comdlg32 version bcrypt crypt32 secur32
    user32 gdi32 shell32 ole32 advapi32
)

if(MSVC)
    target_compile_options(NineRay PRIVATE /W3 /MP /utf-8)
    # The manifest is embedded by res/app.rc.
    target_link_options(NineRay PRIVATE /MANIFEST:NO)
    set_property(TARGET NineRay PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_link_options(NineRay PRIVATE -municode -static)
endif()

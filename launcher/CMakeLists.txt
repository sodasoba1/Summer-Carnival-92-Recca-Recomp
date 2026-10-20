cmake_minimum_required(VERSION 3.20)
project(ReccaLauncher LANGUAGES CXX RC)

add_executable(ReccaLauncher WIN32
    ReccaLauncher.cpp
    ReccaLauncher.rc
)

target_compile_features(ReccaLauncher PRIVATE cxx_std_17)
target_compile_definitions(ReccaLauncher PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00)
target_link_libraries(ReccaLauncher PRIVATE comctl32 comdlg32 bcrypt shell32 ole32 advapi32 uxtheme)

if(MSVC)
    target_compile_options(ReccaLauncher PRIVATE /W4 /permissive- /utf-8)
    target_link_options(ReccaLauncher PRIVATE /SUBSYSTEM:WINDOWS)
endif()

set_target_properties(ReccaLauncher PROPERTIES
    OUTPUT_NAME "ReccaLauncher"
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

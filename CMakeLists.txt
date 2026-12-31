cmake_minimum_required(VERSION 3.16)
project(Win10ColorFilters LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Always build and expose the pure-C++ color math unit tests on every platform.
add_executable(test_color_math
    src/color_math.cpp
    tests/test_color_math.cpp
)
target_include_directories(test_color_math PRIVATE src)
if(MSVC)
    target_compile_options(test_color_math PRIVATE /W4 /permissive-)
else()
    target_compile_options(test_color_math PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME color_math_tests COMMAND test_color_math)

# Native Win32 GUI application (Windows / MinGW-w64 only).
if(WIN32)
    add_executable(Win10ColorFilters WIN32
        src/main.cpp
        src/color_math.cpp
        src/magnifier.cpp
        src/settings.cpp
        src/app_icon.cpp
        src/app.rc
    )
    target_include_directories(Win10ColorFilters PRIVATE src)
    target_compile_definitions(Win10ColorFilters PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
    target_link_libraries(Win10ColorFilters PRIVATE
        user32
        gdi32
        advapi32
        comctl32
        shell32
    )
    if(MSVC)
        target_compile_options(Win10ColorFilters PRIVATE /W4 /permissive- /O2)
        target_link_options(Win10ColorFilters PRIVATE /MANIFEST:NO)
    else()
        target_compile_options(Win10ColorFilters PRIVATE -Wall -Wextra -O2)
        target_link_options(Win10ColorFilters PRIVATE -static-libgcc -static-libstdc++)
    endif()
endif()

cmake_minimum_required(VERSION 3.28)
project(usb_glucose_reader_accu_chek_linux)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)

include(FetchContent)

FetchContent_Declare(
        argh
        GIT_REPOSITORY https://github.com/adishavit/argh.git
        GIT_TAG        master
)

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(argh)

pkg_check_modules(libusb REQUIRED IMPORTED_TARGET libusb-1.0)

add_executable(usb_glucose_reader_accu_chek_linux main.cpp)

target_sources(usb_glucose_reader_accu_chek_linux
        PUBLIC
        FILE_SET CXX_MODULES FILES
        PHD_20601.ixx
        helpers.ixx
        result_handling.ixx
        libusb_helpers.ixx
        PHD_10417.ixx
)


target_include_directories(usb_glucose_reader_accu_chek_linux PRIVATE "${argh_INCLUDE_DIR}")

target_link_libraries(usb_glucose_reader_accu_chek_linux PRIVATE PkgConfig::libusb argh)



cmake_minimum_required(VERSION 4.3)
project(read_accu_chek_guide_me_linux_cpp)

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

add_executable(read_accu_chek_guide_me_linux_cpp main.cpp
        PHD_20601.ixx
        helpers.ixx
        result_handling.ixx
        libusb_helpers.ixx
        PHD_10417.ixx
)

target_sources(read_accu_chek_guide_me_linux_cpp
        PUBLIC
        FILE_SET CXX_MODULES FILES
        PHD_20601.ixx
        helpers.ixx
        result_handling.ixx
        libusb_helpers.ixx
        PHD_10417.ixx
)


target_include_directories(read_accu_chek_guide_me_linux_cpp PRIVATE "${argh_INCLUDE_DIR}")

target_link_libraries(read_accu_chek_guide_me_linux_cpp PRIVATE PkgConfig::libusb argh)
target_link_libraries(read_accu_chek_guide_me_linux_cpp PRIVATE argh)



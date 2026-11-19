cmake_minimum_required(VERSION 4.3)
project(read_accu_chek_guide_me_linux_cpp)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


find_package(PkgConfig REQUIRED)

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

target_link_libraries(read_accu_chek_guide_me_linux_cpp PRIVATE PkgConfig::libusb)
cmake_minimum_required(VERSION 3.20)

project(SimNoC LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SystemCLanguage CONFIG REQUIRED)

add_executable(SimNoC
    src/main.cpp
    src/config.cpp
    src/router.cpp
    src/traffic_gen.cpp
)

target_include_directories(SimNoC PRIVATE include)

target_link_libraries(SimNoC PRIVATE SystemC::systemc)
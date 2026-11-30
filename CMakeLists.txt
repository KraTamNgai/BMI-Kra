cmake_minimum_required(VERSION 3.16)
project(bmi_web_server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(bmi_server src/main.cpp)

if(WIN32)
    target_link_libraries(bmi_server PRIVATE ws2_32)
endif()

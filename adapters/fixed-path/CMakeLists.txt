cmake_minimum_required(VERSION 3.18)
project(fixed_path_adapter)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(${CMAKE_SOURCE_DIR}/spdlog/include)
include_directories(${CMAKE_SOURCE_DIR}/rapidjson)
include_directories(${CMAKE_SOURCE_DIR}/paho-mqtt-cpp-wrapper/include)
include_directories(${CMAKE_SOURCE_DIR})

add_subdirectory(paho-mqtt-cpp-wrapper)

add_executable(FixedPathAdapter main.cpp
        fixedPathSender.cpp
        fixedPathSender.h
        config_reader.hpp
)


target_link_libraries(FixedPathAdapter pthread paho-mqtt-cpp-wrapper paho-mqttpp3 paho-mqtt3as)



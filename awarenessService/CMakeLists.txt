cmake_minimum_required(VERSION 3.18)
project(awarenessService)

# Force Debug build if not specified
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Ensure the -g flag is included for debug builds
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g")



set(CMAKE_CXX_STANDARD 20)


include_directories(${CMAKE_SOURCE_DIR}/awarenessService)
include_directories(${CMAKE_SOURCE_DIR})
include_directories(${CMAKE_SOURCE_DIR}/paho-mqtt-cpp-wrapper/include)
include_directories(${CMAKE_SOURCE_DIR}/rapidjson/include)
include_directories(${CMAKE_SOURCE_DIR}/spdlog/include)


set(SOURCE_FILES
        CamDataReceiver.cpp
        MessageSender.cpp
        VamDataReceiver.cpp
        VruClusterProcessor.cpp
        dataReceiverCommon.cpp
        fileReader.cpp
)

set(HEADER_FILES
        CamDataReceiver.h
        MessageSender.h
        VamDataReceiver.h
        VruClusterProcessor.h
        dataReceiverCommon.h
        fileReader.h
        dataStructures.h
        config_reader.hpp
)

add_subdirectory(paho-mqtt-cpp-wrapper)


add_executable(awarenessService ../main.cpp
        ${SOURCE_FILES}
        ${HEADER_FILES}
)


target_link_libraries(awarenessService pthread paho-mqtt-cpp-wrapper paho-mqttpp3 paho-mqtt3as)

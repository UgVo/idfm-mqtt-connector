cmake_minimum_required(VERSION 3.20)
project(idfm-connector LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(PahoMqttCpp CONFIG REQUIRED)

add_executable(idfm-connector
    src/main.cpp
    src/api_client.cpp
    src/mqtt_publisher.cpp
    src/departures_filter.cpp
)

target_include_directories(idfm-connector PRIVATE src)

target_link_libraries(idfm-connector PRIVATE
    CURL::libcurl
    nlohmann_json::nlohmann_json
    PahoMqttCpp::paho-mqttpp3
)

install(TARGETS idfm-connector DESTINATION bin)

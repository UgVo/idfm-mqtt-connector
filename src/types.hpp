#pragma once
#include <array>
#include <chrono>
#include <map>
#include <string>
#include <vector>

enum class Dir { right, left };

struct LineConfig {
    std::string name;
    std::string stop_name;
    std::string line_ref;
    std::string stop_ref;
    std::string mqtt_topic;
    int         max_departures = 5;

    std::vector<std::string> destinations_right;
    std::vector<std::string> destinations_left;
    std::vector<std::string> ignored_destinations;

    Dir default_dir;
};

struct Departure {
    std::string destination;
    int         wait_minutes;
};

struct LineStatus {
    std::string                                            line_name;
    std::string                                            stop_name;
    std::array<std::map<std::string, std::vector<int>>, 2> departures;
    std::chrono::system_clock::time_point                  updated_at;
};

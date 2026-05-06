#pragma once
#include <chrono>
#include <string>
#include <vector>

struct LineConfig {
    std::string name;
    std::string line_ref;
    std::string stop_ref;
    std::string mqtt_topic;
    int         max_departures = 5;
};

struct Departure {
    enum class Dir { k_up, k_down };
    std::string destination;
    int         wait_minutes;
    Dir         direction;
};

struct LineStatus {
    std::string                           line_name;
    std::vector<Departure>                departures;
    std::chrono::system_clock::time_point updated_at;
};

#pragma once
#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include "types.hpp"

struct MqttConfig {
    std::string broker_url = "tcp://localhost:1883";
    std::string client_id  = "idfm-connector";
    std::string username;
    std::string password;
    int         qos        = 0;
    bool        retain     = false;
};

struct AppConfig {
    std::string             api_key;
    std::string             api_base_url = "https://prim.iledefrance-mobilites.fr/marketplace";
    MqttConfig              mqtt;
    int                     poll_interval_seconds = 60;
    bool                    verbose               = false;
    std::vector<LineConfig> lines;
};

namespace detail {
inline std::string trim(std::string s) {
    const auto not_space = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}
} // namespace detail

inline AppConfig load_config(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open())
        throw std::runtime_error("Cannot open config file: " + path);

    const auto j = nlohmann::json::parse(f);
    AppConfig  cfg;

    cfg.api_key               = detail::trim(j.at("api_key").get<std::string>());
    cfg.poll_interval_seconds = j.value("poll_interval_seconds", 60);
    cfg.verbose               = j.value("verbose", false);

    if (j.contains("api_base_url"))
        cfg.api_base_url = j["api_base_url"].get<std::string>();

    const auto& mqtt    = j.at("mqtt");
    cfg.mqtt.broker_url = mqtt.at("broker_url").get<std::string>();
    cfg.mqtt.client_id  = mqtt.value("client_id", "idfm-connector");
    cfg.mqtt.username   = mqtt.value("username", "");
    cfg.mqtt.password   = mqtt.value("password", "");
    cfg.mqtt.qos        = mqtt.value("qos", 0);
    cfg.mqtt.retain     = mqtt.value("retain", false);

    for (const auto& line : j.at("lines")) {
        LineConfig lc;
        lc.name           = line.at("name").get<std::string>();
        lc.line_ref       = line.at("line_ref").get<std::string>();
        lc.stop_ref       = line.at("stop_ref").get<std::string>();
        lc.mqtt_topic     = line.at("mqtt_topic").get<std::string>();
        lc.max_departures = line.value("max_departures", 5);
        cfg.lines.push_back(std::move(lc));
    }

    return cfg;
}

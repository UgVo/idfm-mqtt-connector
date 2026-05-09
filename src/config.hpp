#pragma once
#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include <iostream>

#include "types.hpp"

struct MqttConfig {
    std::string broker_url = "tcp://localhost:1883";
    std::string client_id  = "idfm-connector";
    std::string username;
    std::string password;
    std::string topic;
    int         qos    = 0;
    bool        retain = false;
    std::string ca_cert;
    std::string client_cert;
    std::string client_key;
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

    const auto jobj = nlohmann::json::parse(f);
    AppConfig  cfg;

    cfg.api_key               = detail::trim(jobj.at("api_key").get<std::string>());
    cfg.poll_interval_seconds = jobj.value("poll_interval_seconds", 60);
    cfg.verbose               = jobj.value("verbose", false);

    if (jobj.contains("api_base_url"))
        cfg.api_base_url = jobj["api_base_url"].get<std::string>();

    const auto& mqtt     = jobj.at("mqtt");
    cfg.mqtt.broker_url  = mqtt.at("broker_url").get<std::string>();
    cfg.mqtt.client_id   = mqtt.value("client_id", "idfm-connector");
    cfg.mqtt.username    = mqtt.value("username", "");
    cfg.mqtt.password    = mqtt.value("password", "");
    cfg.mqtt.topic       = mqtt.value("topic", "");
    cfg.mqtt.qos         = mqtt.value("qos", 0);
    cfg.mqtt.retain      = mqtt.value("retain", false);
    cfg.mqtt.ca_cert     = mqtt.value("ca_cert", "");
    cfg.mqtt.client_cert = mqtt.value("client_cert", "");
    cfg.mqtt.client_key  = mqtt.value("client_key", "");

    const auto check_file = [](const std::string& path, const std::string& label) {
        if (!path.empty() && !std::ifstream(path).good())
            throw std::runtime_error("Cannot open " + label + ": " + path);
    };
    check_file(cfg.mqtt.ca_cert,     "ca_cert");
    check_file(cfg.mqtt.client_cert, "client_cert");
    check_file(cfg.mqtt.client_key,  "client_key");

    for (const auto& line : jobj.at("lines")) {
        LineConfig lc;
        lc.name      = line.at("name").get<std::string>();
        lc.stop_name = line.at("stop_name").get<std::string>();
        std::cout << lc.stop_name << std::endl;
        lc.line_ref       = line.at("line_ref").get<std::string>();
        lc.stop_ref       = line.at("stop_ref").get<std::string>();
        lc.max_departures = line.value("max_departures", 5);
        lc.default_dir =
            line.at("default_dir").get<std::string>() == "right" ? Dir::right : Dir::left;
        for (auto& destination : line.at("destinations_right")) {
            lc.destinations_right.push_back(destination.get<std::string>());
        }
        for (auto& destination : line.at("destinations_left")) {
            lc.destinations_left.push_back(destination.get<std::string>());
        }
        for (auto& destination : line.at("ignored_destinations")) {
            lc.ignored_destinations.push_back(destination.get<std::string>());
        }

        cfg.lines.push_back(std::move(lc));
    }

    return cfg;
}

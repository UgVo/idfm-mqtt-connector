#include "mqtt_publisher.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

MqttPublisher::MqttPublisher(const MqttConfig& cfg)
    : client_(cfg.broker_url, cfg.client_id), cfg_(cfg) {

    mqtt::connect_options opts;
    opts.set_clean_session(true);
    opts.set_automatic_reconnect(true);
    opts.set_keep_alive_interval(30);
    if (!cfg.username.empty()) {
        opts.set_user_name(cfg.username);
        opts.set_password(cfg.password);
    }

    mqtt::ssl_options ssl_opts;
    if (!cfg.ca_cert.empty()) {
        if (cfg.broker_url.substr(0, 6) != "ssl://")
            std::cerr << "Warning: ca_cert is set but broker_url does not start with ssl://\n";
        ssl_opts.set_trust_store(cfg.ca_cert);
        if (!cfg.client_cert.empty() && !cfg.client_key.empty()) {
            ssl_opts.set_key_store(cfg.client_cert);
            ssl_opts.set_private_key(cfg.client_key);
        }
        opts.set_ssl(ssl_opts);
    }

    try {
        client_.connect(opts)->wait();
    } catch (const mqtt::exception& e) {
        throw std::runtime_error("MQTT connect failed: " + std::string(e.what()));
    }
}

MqttPublisher::~MqttPublisher() {
    try {
        client_.disconnect()->wait();
    } catch (...) {
    }
}

void MqttPublisher::publish(const std::string& topic, const std::vector<LineStatus>& status) {
    const std::string payload = format_payload(status);
    auto              msg     = mqtt::make_message(topic, payload, cfg_.qos, cfg_.retain);
    try {
        client_.publish(msg)->wait_for(std::chrono::seconds(5));
    } catch (const mqtt::exception& e) {
        std::cerr << "MQTT publish error on [" << topic << "]: " << e.what() << "\n";
    }
}

std::string MqttPublisher::format_payload(const std::vector<LineStatus>& status) const {
    using json = nlohmann::json;

    json jobj;
    for (auto&& lineStatus : status) {
        json jobj_line;
        for (const auto& dep : lineStatus.departures.at(0)) {
            jobj_line["departures_left"].push_back(
                {{"destination", dep.first}, {"wait_min", dep.second}});
        }
        for (const auto& dep : lineStatus.departures.at(1)) {
            jobj_line["departures_right"].push_back(
                {{"destination", dep.first}, {"wait_min", dep.second}});
        }
        jobj_line["line_name"] = lineStatus.line_name;
        jobj_line["stop_name"] = lineStatus.stop_name;

        jobj.push_back(jobj_line);
    }

    return jobj.dump();
}

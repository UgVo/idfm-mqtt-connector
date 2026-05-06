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

void MqttPublisher::publish(const std::string& topic, const LineStatus& status) {
    const std::string payload = format_payload(status);
    auto              msg     = mqtt::make_message(topic, payload, cfg_.qos, cfg_.retain);
    try {
        client_.publish(msg)->wait_for(std::chrono::seconds(5));
    } catch (const mqtt::exception& e) {
        std::cerr << "MQTT publish error on [" << topic << "]: " << e.what() << "\n";
    }
}

std::string MqttPublisher::format_payload(const LineStatus& status) const {
    using json = nlohmann::json;

    json jobj;
    jobj["departures"] = json::array();
    for (const auto& dep : status.departures)
        jobj["departures"].push_back(
            {{"destination", dep.destination}, {"wait_min", dep.wait_minutes}});

    const auto         t = std::chrono::system_clock::to_time_t(status.updated_at);
    std::ostringstream oss;
    oss << std::put_time(std::gmtime(&t), "%Y-%m-%dT%H:%M:%SZ");
    jobj["updated_at"] = oss.str();

    return jobj.dump();
}

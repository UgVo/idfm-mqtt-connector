#pragma once
#include <string>

#include <mqtt/async_client.h>

#include "config.hpp"
#include "types.hpp"

class MqttPublisher {
public:
    explicit MqttPublisher(const MqttConfig& cfg);
    ~MqttPublisher();

    void publish(const std::string& topic, const LineStatus& status);

private:
    std::string format_payload(const LineStatus& status) const;

    mqtt::async_client client_;
    MqttConfig         cfg_;
};

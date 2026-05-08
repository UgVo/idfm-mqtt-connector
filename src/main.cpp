#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <thread>

#include "api_client.hpp"
#include "config.hpp"
#include "departures_filter.hpp"
#include "mqtt_publisher.hpp"

static std::atomic<bool> g_running{true};

static void signal_handler(int) { g_running = false; }

int main(int argc, char* argv[]) {
    const std::string config_path = (argc > 1) ? argv[1] : "config.json";

    AppConfig cfg;
    try {
        cfg = load_config(config_path);
    } catch (const std::exception& e) {
        std::cerr << "Config error: " << e.what() << "\n";
        return 1;
    }

    ApiClient     api(cfg);
    MqttPublisher mqtt(cfg.mqtt);

    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    std::cout << "idfm-connector started (" << cfg.lines.size() << " line(s), poll every "
              << cfg.poll_interval_seconds << "s)\n";

    auto next_poll = std::chrono::steady_clock::now();

    while (g_running) {
        std::this_thread::sleep_until(next_poll);
        next_poll += std::chrono::seconds(cfg.poll_interval_seconds);

        if (!g_running) {
            break;
        }

        std::vector<LineStatus> status;
        for (const auto& line : cfg.lines) {
            status.emplace_back(
                LineStatus{.line_name  = line.name,
                           .stop_name  = line.stop_name,
                           .departures = filter_departures(api.fetch_departures(line), line),
                           .updated_at = std::chrono::system_clock::now()});
        }
        mqtt.publish(cfg.mqtt.topic, status);
    }

    std::cout << "Shutting down\n";
    return 0;
}

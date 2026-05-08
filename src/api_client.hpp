#pragma once
#include <string>
#include <vector>

#include "config.hpp"
#include "types.hpp"

class ApiClient {
public:
    explicit ApiClient(const AppConfig& cfg);
    ~ApiClient();

    std::map<std::string, std::vector<int>> fetch_departures(const LineConfig& line);

private:
    std::string                             http_get(const std::string& url) const;
    std::map<std::string, std::vector<int>> parse_response(const std::string& body,
                                                           int                max_deps) const;
    static int                              compute_wait_minutes(const std::string& iso_time);

    const AppConfig& cfg_;
};

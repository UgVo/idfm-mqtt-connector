#include "api_client.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <map>
#include <stdexcept>

#include <curl/curl.h>
#include <nlohmann/json.hpp>

namespace {

size_t write_cb(char* buf, size_t size, size_t nmemb, void* userp) {
    static_cast<std::string*>(userp)->append(buf, size * nmemb);
    return size * nmemb;
}

} // namespace

ApiClient::ApiClient(const AppConfig& cfg) : cfg_(cfg) { curl_global_init(CURL_GLOBAL_DEFAULT); }

ApiClient::~ApiClient() { curl_global_cleanup(); }

std::map<std::string, std::vector<int>> ApiClient::fetch_departures(const LineConfig& line) {
    const std::string url = cfg_.api_base_url +
                            "/stop-monitoring"
                            "?MonitoringRef=" +
                            line.stop_ref + "&LineRef=" + line.line_ref;

    try {
        return parse_response(http_get(url), line.max_departures);
    } catch (const std::exception& e) {
        std::cerr << "[" << line.name << "] fetch error: " << e.what() << "\n";
        return {};
    }
}

std::string ApiClient::http_get(const std::string& url) const {
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("curl_easy_init failed");
    }

    struct Guard {
        CURL*       handle;
        curl_slist* headers = nullptr;
        ~Guard() {
            curl_easy_cleanup(handle);
            curl_slist_free_all(headers);
        }
    } guard{curl};

    const std::string apikey_hdr = "apikey: " + cfg_.api_key;
    guard.headers                = curl_slist_append(guard.headers, apikey_hdr.c_str());
    guard.headers                = curl_slist_append(guard.headers, "Accept: application/json");

    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, guard.headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    if (cfg_.verbose) {
        curl_easy_setopt(curl, CURLOPT_VERBOSE, 1L);
    }

    const CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        throw std::runtime_error(curl_easy_strerror(res));
    }

    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    if (cfg_.verbose) {
        std::cerr << "[debug] HTTP " << http_code << " body: " << response << "\n";
    }

    // PRIM may return 400 with a SIRI ErrorCondition body — let parse_response handle it
    if (http_code != 200 && http_code != 400) {
        throw std::runtime_error("HTTP " + std::to_string(http_code) + " — " + response);
    }

    return response;
}

std::map<std::string, std::vector<int>> ApiClient::parse_response(const std::string& body,
                                                                  int max_deps) const {
    using json = nlohmann::json;

    const auto j = json::parse(body);

    std::map<std::string, std::vector<int>> deps_map;

    const auto& delivery = j.at("Siri").at("ServiceDelivery").at("StopMonitoringDelivery");
    if (delivery.empty()) {
        return deps_map;
    }

    const auto& d0 = delivery[0];

    if (d0.contains("ErrorCondition")) {
        const auto& err = d0["ErrorCondition"]["ErrorInformation"];
        throw std::runtime_error(err.value("ErrorText", "SIRI error"));
    }

    if (!d0.contains("MonitoredStopVisit")) {
        return deps_map;
    }

    for (const auto& visit : d0["MonitoredStopVisit"]) {
        const auto& journey = visit.at("MonitoredVehicleJourney");
        const auto& call    = journey.at("MonitoredCall");

        std::string dep_time;
        if (call.contains("ExpectedDepartureTime") && !call["ExpectedDepartureTime"].is_null()) {
            dep_time = call["ExpectedDepartureTime"].get<std::string>();
        } else if (call.contains("AimedDepartureTime") && !call["AimedDepartureTime"].is_null()) {
            dep_time = call["AimedDepartureTime"].get<std::string>();
        } else {
            continue;
        }

        std::string dest;
        if (journey.contains("DestinationName") && !journey["DestinationName"].empty()) {
            dest = journey["DestinationName"][0]["value"].get<std::string>();
        }

        const int wait = compute_wait_minutes(dep_time);

        // Keep departures that haven't left yet (small negative grace for already-boarding trains)
        if (wait >= -1) {
            if (deps_map.contains(dest)) {
                // Discard the entry with exact same destination and waiting time. Those are errors
                // from the API
                if (deps_map.at(dest).empty() || deps_map.at(dest).back() != wait) {
                    deps_map.at(dest).push_back(wait);
                }
            } else {
                deps_map.insert(std::make_pair(dest, std::vector<int>{wait}));
            }
        }
    }

    for (auto&& destination : deps_map) {
        std::sort(destination.second.begin(), destination.second.end(), std::less<int>());
    }

    return deps_map;
}

int ApiClient::compute_wait_minutes(const std::string& iso_time) {
    // Parse ISO 8601: "2024-01-15T10:35:00+01:00"
    struct tm   tm  = {};
    const char* ptr = strptime(iso_time.c_str(), "%Y-%m-%dT%H:%M:%S", &tm);

    int tz_offset_sec = 0;
    if (ptr && (*ptr == '+' || *ptr == '-')) {
        const int sign = (*ptr == '+') ? 1 : -1;
        int       hh = 0, mm = 0;
        std::sscanf(ptr + 1, "%d:%d", &hh, &mm);
        tz_offset_sec = sign * (hh * 3600 + mm * 60);
    }

    // timegm treats tm as UTC; subtract the offset to get true UTC departure
    const time_t dep_utc = timegm(&tm) - tz_offset_sec;
    const time_t now_utc = time(nullptr);

    return static_cast<int>((dep_utc - now_utc + 30) / 60);
}

#include "departures_filter.hpp"

#include <algorithm>
#include <iostream>
#include <map>

std::array<std::map<std::string, std::vector<int>>, 2>
filter_departures(const std::map<std::string, std::vector<int>>& departures,
                  const LineConfig&                              line) {
    std::array<std::map<std::string, std::vector<int>>, 2> res;

    auto& ignored   = line.ignored_destinations;
    auto& dst_right = line.destinations_right;
    auto& dst_left  = line.destinations_left;

    for (auto&& departure : departures) {
        std::cout << departure.first << ": ";
        for (auto& wait : departure.second) {
            std::cout << wait << " ";
        }
        std::cout << std::endl;
        if (std::find(ignored.begin(), ignored.end(), departure.first) != ignored.end()) {
            continue;
        }

        if (std::find(dst_left.begin(), dst_left.end(), departure.first) != dst_left.end()) {
            res.at(0).insert(departure);
        } else {
            res.at(1).insert(departure);
        }
    }

    return res;
}
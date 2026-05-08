#pragma once

#include "types.hpp"
#include <map>

std::array<std::map<std::string, std::vector<int>>, 2>
filter_departures(const std::map<std::string, std::vector<int>>& departures,
                  const LineConfig&                              line);
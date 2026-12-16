#pragma once
#include "Metrics.hpp"
#include <string>
#include <vector>

struct Settings {
    int interval;
    Values limits;
};

Settings readSettings(const std::string &path);

struct Alerts {
    std::array<bool, 4> active{};
    std::vector<std::string> update(const Values &values, const Values &limits);
};

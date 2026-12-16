#include "Settings.hpp"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>

static std::string trim(const std::string &text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos)
        return {};
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

Settings readSettings(const std::string &path) {
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("Cannot open config file " + path);

    std::map<std::string, std::string> entries;
    std::string line;
    while (std::getline(file, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#')
            continue;
        const auto sep = line.find('=');
        const auto key = trim(line.substr(0, sep));
        if (sep == std::string::npos || sep != line.rfind('=') || key.empty() || entries.count(key))
            throw std::runtime_error("Invalid or duplicate config entry: " + line);
        entries[key] = trim(line.substr(sep + 1));
    }
    if (file.bad())
        throw std::runtime_error("Cannot read config file " + path);

    // Удаляем обработанные ключи, чтобы заметить опечатки в остальных.
    auto number = [&](const std::string &key, double max, bool integer = false) {
        std::istringstream input(entries[key]);
        double value;
        if (!(input >> value) || !input.eof() || !std::isfinite(value) || value <= 0 ||
            value > max || (integer && std::floor(value) != value))
            throw std::runtime_error("Missing or invalid setting: " + key);
        entries.erase(key);
        return value;
    };
    Settings result{int(number("interval_seconds", 3600, true)),
                    {number("cpu_percent", 100), number("memory_percent", 100),
                     number("disk_percent", 100), number("network_mib_s", 1e9)}};
    if (!entries.empty())
        throw std::runtime_error("Unknown setting: " + entries.begin()->first);
    return result;
}

std::vector<std::string> Alerts::update(const Values &values, const Values &limits) {
    static const char *names[] = {"CPU", "Memory", "Disk /", "Network"};
    std::vector<std::string> messages;
    for (int i = 0; i < 4; ++i) {
        const bool high = values[i] > limits[i];
        // Сообщаем только о смене состояния.
        if (high == active[i])
            continue;
        active[i] = high;
        const char *unit = i == 3 ? " MiB/s" : "%";
        std::ostringstream message;
        message << (high ? "ALERT " : "OK ") << names[i] << ": "
                << std::fixed << std::setprecision(i == 3 ? 3 : 1) << values[i] << unit
                << " (threshold: " << std::defaultfloat << std::setprecision(6) << limits[i]
                << unit << ")";
        messages.push_back(message.str());
    }
    return messages;
}

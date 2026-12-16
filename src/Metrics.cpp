#include "Metrics.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <sys/statvfs.h>

Counters parseCounters(std::istream &cpu, std::istream &net) {
    Counters result;
    std::string name;
    uint64_t user, nice, system, idle, wait, irq, softirq, steal;
    if (!(cpu >> name >> user >> nice >> system >> idle >> wait >> irq >> softirq >> steal) ||
        name != "cpu")
        throw std::runtime_error("Cannot read CPU counters from /proc/stat");
    // guest и guest_nice уже входят в user и nice.
    result.busy = user + nice + system + irq + softirq + steal;
    result.idle = idle + wait;

    std::string line;
    if (!std::getline(net, line) || !std::getline(net, line))
        throw std::runtime_error("Cannot read network counters from /proc/net/dev");
    while (std::getline(net, line)) {
        const auto colon = line.rfind(':');
        if (colon == std::string::npos)
            throw std::runtime_error("Invalid line in /proc/net/dev");
        std::istringstream interface(line.substr(0, colon));
        if (!(interface >> name))
            throw std::runtime_error("Missing network interface name in /proc/net/dev");
        if (name == "lo")
            continue;
        std::istringstream fields(line.substr(colon + 1));
        uint64_t rx, tx, unused;
        // RX — первое поле после двоеточия, TX — девятое.
        fields >> rx;
        for (int i = 0; i < 7; ++i)
            fields >> unused;
        if (!(fields >> tx))
            throw std::runtime_error("Missing RX/TX counters in /proc/net/dev");
        result.bytes[name] = rx + tx;
    }
    result.time = Clock::now();
    return result;
}

Counters readCounters() {
    std::ifstream cpu("/proc/stat"), net("/proc/net/dev");
    return parseCounters(cpu, net);
}

double memoryUsage(std::istream &mem) {
    std::string line, key;
    uint64_t total = 0, available = 0;
    bool found = false;
    while (std::getline(mem, line)) {
        std::istringstream row(line);
        row >> key;
        if (key == "MemTotal:")
            row >> total;
        if (key == "MemAvailable:")
            found = bool(row >> available);
        if (total && found)
            break;
    }
    if (!total || !found || available > total)
        throw std::runtime_error("Invalid memory statistics in /proc/meminfo");
    return 100.0 * (total - available) / total;
}

double diskUsage() {
    struct statvfs fs{};
    if (statvfs("/", &fs) != 0 || !fs.f_blocks || fs.f_bfree > fs.f_blocks)
        throw std::runtime_error("Cannot determine disk usage for /");
    return 100.0 * (fs.f_blocks - fs.f_bfree) / fs.f_blocks;
}

Values calculate(const Counters &before, const Counters &now, double memory, double disk) {
    const double seconds = std::chrono::duration<double>(now.time - before.time).count();
    if (seconds <= 0 || now.busy < before.busy || now.idle < before.idle)
        throw std::runtime_error("CPU counters reset or elapsed time is invalid");
    const auto busy = now.busy - before.busy;
    const auto total = busy + (now.idle - before.idle);
    if (!total)
        throw std::runtime_error("CPU counters have not advanced");

    // Новый интерфейс начнём учитывать со следующего замера.
    double bytes = 0;
    for (const auto &[name, value] : now.bytes) {
        const auto old = before.bytes.find(name);
        if (old != before.bytes.end() && value >= old->second)
            bytes += value - old->second;
    }
    return {100.0 * busy / total, memory, disk, bytes / seconds / 1048576.0};
}

#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <istream>
#include <map>
#include <string>

using Values = std::array<double, 4>; // CPU, RAM, корневой раздел, сеть
using Clock = std::chrono::steady_clock;

struct Counters {
    uint64_t busy = 0;
    uint64_t idle = 0;
    std::map<std::string, uint64_t> bytes;
    Clock::time_point time;
};

Counters parseCounters(std::istream &cpu, std::istream &net);
Counters readCounters();
double memoryUsage(std::istream &mem);
double diskUsage();
Values calculate(const Counters &before, const Counters &now, double memory, double disk);

#include "Settings.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

static void check(bool passed, const char *description) {
    if (!passed)
        throw std::runtime_error(description);
}

int main() {
    std::istringstream cpu("cpu 10 0 15 70 5 0 0 0 7 0");
    std::istringstream net("header\nheader\n"
                           "lo: 987 0 0 0 0 0 0 0 987\n"
                           "eth0: 1048576 0 0 0 0 0 0 0 1048576\n");
    std::istringstream mem("MemTotal: 1000 kB\nMemAvailable: 600 kB\n");
    auto now = parseCounters(cpu, net);
    Counters before;
    before.time = now.time - std::chrono::seconds(2);
    before.bytes["eth0"] = 0;
    auto values = calculate(before, now, memoryUsage(mem), 55);
    check(values == Values{25, 40, 55, 1}, "CPU, RAM, DISK, NET");
    check(now.bytes.count("lo") == 0, "loopback");
    before.bytes["eth0"] = 9999999;
    check(calculate(before, now, 0, 0)[3] == 0, "counter reset");

    Alerts alerts;
    Values limits{25, 30, 70, 5};
    const std::vector<std::string> high{"ALERT Memory: 40.0% (threshold: 30%)"};
    const std::vector<std::string> normal{"OK Memory: 30.0% (threshold: 30%)"};
    check(alerts.update(values, limits) == high, "alert");
    check(alerts.update(values, limits).empty(), "duplicate alert");
    check(alerts.update(limits, limits) == normal, "recovery");
    std::cout << "OK\n";
}

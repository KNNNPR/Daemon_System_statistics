#include "Settings.hpp"
#include <csignal>
#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <sys/file.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

static volatile std::sig_atomic_t stopRequested = 0;

static void requestStop(int) { stopRequested = 1; }

// Одна строка — один замер или одно событие.
static void writeLog(int fd, const std::string &message) {
  const auto now = std::time(nullptr);
  std::tm local{};
  localtime_r(&now, &local);
  std::ostringstream line;
  line << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << ' ' << message << '\n';
  if (message.compare(0, 5, "DATA ") != 0)
    std::cerr << line.str();
  if (dprintf(fd, "%s", line.str().c_str()) < 0)
    throw std::runtime_error("Cannot write to the log file");
}

static std::string formatSample(const Values &v) {
  std::ostringstream sample;
  sample << std::fixed << std::setprecision(2)
         << "DATA CPU=" << v[0] << "% RAM=" << v[1] << "% DISK=" << v[2]
         << "% NET=" << std::setprecision(3) << v[3] << "MiB/s";
  return sample.str();
}

static void monitor(int fd, const Settings &settings) {
  Alerts alerts;
  auto previous = readCounters();
  writeLog(fd, "START Service started. Sampling interval: " +
                   std::to_string(settings.interval) + " s");

  while (!stopRequested) {
    // Проверяем флаг раз в секунду, даже если интервал равен часу.
    for (int i = 0; i < settings.interval && !stopRequested; ++i)
      std::this_thread::sleep_for(std::chrono::seconds(1));
    if (stopRequested)
      break;

    auto current = readCounters();
    std::ifstream mem("/proc/meminfo");
    auto values = calculate(previous, current, memoryUsage(mem), diskUsage());
    previous = current;

    writeLog(fd, formatSample(values));
    for (const auto &message : alerts.update(values, settings.limits))
      writeLog(fd, message);
  }
  writeLog(fd, "STOP Service stopped");
}

int main(int argc, char **argv) {
  if (argc != 1 && argc != 3) {
    std::cerr << "Usage: resource-monitord [config_file log_file]\n";
    return 1;
  }
  umask(0027);
  std::signal(SIGINT, requestStop);
  std::signal(SIGTERM, requestStop);
  const char *config = argc == 3 ? argv[1] : "/etc/resource-monitor.conf";
  const char *path = argc == 3 ? argv[2] : "/var/log/resource-monitor/monitor.log";

  // Один сборщик пишет в журнал. Обычному чтению блокировка не мешает.
  const int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0640);
  if (fd < 0) {
    std::perror(path);
    return 1;
  }
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
    std::cerr << "Cannot lock log file: " << path << '\n';
    close(fd);
    return 1;
  }

  int result = 0;
  try {
    monitor(fd, readSettings(config));
  } catch (const std::exception &error) {
    try {
      writeLog(fd, std::string("ERROR ") + error.what());
    } catch (const std::exception &) {
      // writeLog уже вывел ошибку в stderr, даже если запись в файл не удалась.
    }
    result = 1;
  }
  close(fd); // Linux автоматически снимает блокировку.
  return result;
}

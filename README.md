# ResourceMonitor

ResourceMonitor is a Linux daemon written in C++17 that tracks CPU usage, memory usage, disk space on the root filesystem, and network throughput. It writes measurements and alerts to a plain text log. You can set the sampling interval and alert thresholds in `monitor.conf`.

The daemon runs independently or as a systemd service. An optional Qt 6 viewer displays recent measurements, averages, peak values, and alerts.

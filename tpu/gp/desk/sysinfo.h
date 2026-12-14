// SPDX-License-Identifier: GPL-3.0-or-later
// System figures for the monitor app: CPU load, memory, CMA, network, uptime (from /proc).
#pragma once
#include <stdio.h>
#include <string.h>

#include <string>

struct SysInfo {
  unsigned long long busy = 0, total = 0;
  unsigned long long rx = 0, tx = 0;
  double cpu = 0, rx_rate = 0, tx_rate = 0;  // %, bytes/s
  long mem_total = 0, mem_avail = 0, cma_total = 0, cma_free = 0;  // kB
  double uptime = 0, load1 = 0;
  int procs = 0;

  void sample(double dt) {
    FILE *f = fopen("/proc/stat", "r");
    if (f) {
      unsigned long long v[8] = {};
      if (fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) >= 4) {
        unsigned long long t = 0;
        for (auto x : v) t += x;
        unsigned long long b = t - v[3] - v[4];
        if (total && t > total) cpu = 100.0 * (double)(b - busy) / (double)(t - total);
        busy = b, total = t;
      }
      fclose(f);
    }
    f = fopen("/proc/meminfo", "r");
    if (f) {
      char k[64];
      long val;
      while (fscanf(f, "%63s %ld kB\n", k, &val) == 2) {
        if (!strcmp(k, "MemTotal:")) mem_total = val;
        else if (!strcmp(k, "MemAvailable:")) mem_avail = val;
        else if (!strcmp(k, "CmaTotal:")) cma_total = val;
        else if (!strcmp(k, "CmaFree:")) cma_free = val;
      }
      fclose(f);
    }
    f = fopen("/proc/net/dev", "r");
    if (f) {
      char line[512];
      unsigned long long r = 0, t = 0;
      while (fgets(line, sizeof line, f)) {
        char *c = strchr(line, ':');
        if (!c || strstr(line, "lo:")) continue;
        unsigned long long a[16] = {};
        if (sscanf(c + 1, "%llu %llu %llu %llu %llu %llu %llu %llu %llu", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7], &a[8]) == 9)
          r += a[0], t += a[8];
      }
      fclose(f);
      if (rx && dt > 0) rx_rate = (double)(r - rx) / dt, tx_rate = (double)(t - tx) / dt;
      rx = r, tx = t;
    }
    f = fopen("/proc/uptime", "r");
    if (f) {
      if (fscanf(f, "%lf", &uptime) != 1) uptime = 0;
      fclose(f);
    }
    f = fopen("/proc/loadavg", "r");
    if (f) {
      int run = 0;
      if (fscanf(f, "%lf %*f %*f %d/%d", &load1, &run, &procs) != 3) procs = 0;
      fclose(f);
    }
  }
};

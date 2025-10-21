//
// Created by chenjiachuan on 2019/8/16.
//
#include "xwatchdog.h"

#include <fcntl.h>
#include <linux/input.h>
#include <linux/types.h>
#include <linux/watchdog.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/spdlog.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sys/times.h>
#include <sys/types.h>
#include <unistd.h>

#include <chrono>
#include <fstream>
#include <iostream>
#include <mutex>
#include <random>
#include <thread>

#include "handy/daemon.h"
#include "handy/util.h"

using namespace std;
using namespace handy;

void xwatchdog::sendWatchDog() {
  static std::once_flag onceDo;
  call_once(onceDo, [this] {
    int retry = 3;
    do {
      process::processKillName("watchdog");
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      watchDog = open("/dev/watchdog", O_RDWR);
      if (watchDog == -1) {
        SPDLOG_ERROR("open watchdog fail, errno {0}", strerror(errno));
      }
      --retry;
    } while (watchDog == -1 && retry > 0);

    int timeout = 10;
    int ret;
    try {
      ret = ioctl(watchDog, WDIOC_SETTIMEOUT, &timeout);
      if (ret < 0) {
        SPDLOG_ERROR("watchdog set timeout {0} failed, error {1}", timeout,
                     strerror(errno));
        do {
          timeout = 8;
          ret = ioctl(watchDog, WDIOC_SETTIMEOUT, &timeout);
          if (ret < 0) {
            SPDLOG_ERROR("watchdog set timeout {0} failed, error {1}", timeout,
                         strerror(errno));
          } else {
            SPDLOG_ERROR("watchdog set timeout {0} ok", timeout);
            break;
          }
          timeout = 5;
          ret = ioctl(watchDog, WDIOC_SETTIMEOUT, &timeout);
          if (ret < 0) {
            SPDLOG_ERROR("watchdog set timeout {0} failed, error {1}", timeout,
                         strerror(errno));
          } else {
            SPDLOG_ERROR("watchdog set timeout {0} ok", timeout);
            break;
          }
        } while (false);
      } else {
        SPDLOG_ERROR("watchdog set timeout {0} ok", timeout);
      }
    } catch (...) {
      SPDLOG_ERROR("watchdog set catch excwption");
    }
  });
  if (watchDog != -1) {
    try {
      int ret = ioctl(watchDog, WDIOC_KEEPALIVE, 0);
      if (ret < 0) {
        SPDLOG_ERROR("watchdog run failed, errno {0}", strerror(errno));
      } else {
        SPDLOG_INFO("watchdog run");
      }
    } catch (...) {
      SPDLOG_ERROR("watchdog catch excwption");
    }
  }
}

void initLog() {
  auto logger = spdlog::rotating_logger_mt(
      "xwatchdog", "/xbrother/data/log/xwatchdog.log", 1048576, 3);

  spdlog::set_default_logger(logger);
  logger->set_pattern("[%m-%d %H:%M:%S][%t][%s:%#][%L] : %v");
  spdlog::set_level(static_cast<spdlog::level::level_enum>(3));
  spdlog::flush_on(static_cast<spdlog::level::level_enum>(3));
}

TimerId xwatchdog::addTask(int64_t milli, const Task &task, int64_t interval) {
  return base_.runAt(milli, task, interval);
}

void xwatchdog::run() {
  //定时上报syswatch上的机器信息
  // 1000 * 60 * 5); 定时喂狗
  addTask(
      1000, [this] { sendWatchDog(); }, 500);
  base_.loop();
}

int main(int argc, char **argv) {
  initLog();

  //注册信号，通过kill -TERM结束程序，不允许杀死看门狗
  signal(SIGTERM, [](int sig) {
    SPDLOG_ERROR("!!!!!!! receive signal [SIGTERM] !!!!!!!");
  });

  xwatchdog watchdog;
  watchdog.run();

  return 0;
}

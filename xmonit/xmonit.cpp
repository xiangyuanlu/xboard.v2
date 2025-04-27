#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/types.h>
#include <linux/watchdog.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/spdlog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <thread>

#include "handy/conn.h"
#include "handy/daemon.h"
#include "handy/event_base.h"
#include "handy/slice.h"
#include "handy/threads.h"
#include "handy/util.h"
using namespace std;
using namespace handy;

#define BUF_SIZE 1024
pid_t getPidbyName(const std::string &processName) {
  DIR *dir;
  struct dirent *ptr;
  FILE *fp;
  char filepath[50];
  char cur_task_name[50];
  char buf[BUF_SIZE];
  pid_t pid = -1;
  dir = opendir("/proc");
  if (NULL != dir) {
    while ((ptr = readdir(dir)) != NULL)  //循环读取/proc下的每一个文件/文件夹
    {
      try {
        //如果读取到的是"."或者".."则跳过，读取到的不是文件夹名字也跳过
        if ((strcmp(ptr->d_name, ".") == 0) || (strcmp(ptr->d_name, "..") == 0))
          continue;
        if (DT_DIR != ptr->d_type) continue;

        sprintf(filepath, "/proc/%s/status",
                ptr->d_name);  //生成要读取的文件的路径
        fp = fopen(filepath, "r");
        if (NULL != fp) {
          if (fgets(buf, BUF_SIZE - 1, fp) == NULL) {
            fclose(fp);
            continue;
          }
          sscanf(buf, "%*s %s", cur_task_name);

          //如果文件内容满足要求则打印路径的名字（即进程的PID）
          if (!strcmp(processName.c_str(), cur_task_name)) {
            pid = atoi(ptr->d_name);
            fclose(fp);
            break;
          }
          fclose(fp);
        }
      } catch (...) {
        SPDLOG_ERROR("getPidbyName catch exception");
      }
    }
    closedir(dir);
  }
  return pid;
}

bool is_process_running(const string &process_name) {
  int ret = getPidbyName(process_name);
  return ret > 0;
}
static atomic_bool isInit;

void MonitSysWatch() {
  try {
    if (!is_process_running("syswatch")) {
      SPDLOG_ERROR("syswatch is not running");
      if (isInit.load()) {
        isInit.store(false);
        int status =
            system("sh /home/xbrother/app/install.sh -i  > /dev/null 2>&1");
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
          SPDLOG_ERROR("reinstall successfully");
        } else {
          SPDLOG_ERROR("reinstall failed");
        }
      } else {
        int status = system(
            "/home/xbrother/app/syswatch/syswatch -p "
            "/home/xbrother/app/syswatch/syswatch.ini &");
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
          SPDLOG_ERROR("start syswatch successfully");
        } else {
          SPDLOG_ERROR("start syswatch failed");
        }
      }
    } else {
      if (isInit.load()) {
        isInit.store(false);
        SPDLOG_ERROR("syswatch is running");
      }
    }
  } catch (...) {
    SPDLOG_ERROR("catch exp");
  }
}

int main(int argc, char *argv[]) {
  //注册信号，通过kill -TERM结束程序
  signal(SIGTERM, [](int sig) {
    SPDLOG_ERROR("!!!!!!! receive signal [SIGTERM] !!!!!!!");
  });

  auto logger = spdlog::rotating_logger_mt(
      "xmonit", "/xbrother/data/log/xmonit.log", 1048576, 3);

  spdlog::set_default_logger(logger);
  logger->set_pattern("[%m-%d %H:%M:%S][%t][%s:%#][%L] : %v");
  spdlog::set_level(static_cast<spdlog::level::level_enum>(3));
  spdlog::flush_on(static_cast<spdlog::level::level_enum>(3));

  SPDLOG_ERROR("xmonit is running");
  isInit.store(true);
  try {
    handy::EventBase base;
    base.runAt(
        1000 * 120, []() { MonitSysWatch(); }, 1000 * 20);
    base.loop();
  } catch (...) {
    SPDLOG_ERROR("catch exp on init");
  }
  SPDLOG_ERROR("xmonit is ending");

  return 0;
}
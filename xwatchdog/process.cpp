#include "process.h"

#include <dirent.h>
#include <fcntl.h>
#include <spdlog/spdlog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <iostream>
#include <sstream>

#include "handy/file.h"

using namespace std;
using namespace handy;

#define BUF_SIZE 1024
pid_t process::getPidbyName(const std::string &processName) {
  DIR *dir;
  struct dirent *ptr;
  FILE *fp;
  char filepath[50];
  char cur_task_name[50];
  char buf[BUF_SIZE];
  pid_t pid;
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

void process::processKillName(const std::string &proName) {
  int pid = getPidbyName(proName);
  try {
    int ret = kill(pid, SIGKILL);
    if (ret < 0) {
      SPDLOG_ERROR("kill {0} failed, error {1}", proName.c_str(),
                   strerror(errno));
    }
  } catch (...) {
    SPDLOG_ERROR("processKillName catch exception");
  }
}

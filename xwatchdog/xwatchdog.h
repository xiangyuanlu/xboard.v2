//
// Created by chenjiachuan on 2019/8/14.
//
#ifndef XBOARD_WATCHDOG_H
#define XBOARD_WATCHDOG_H

#include <signal.h>
#include <unistd.h>

#include <string>

#include "handy/conn.h"
#include "handy/event_base.h"
#include "handy/slice.h"
#include "handy/threads.h"
#include "process.h"

class xwatchdog {
 public:
  //处理命令行消息
  void parseCommandLine(int argc, char **args);
  //注册信号
  void regSignal();
  //注销信号
  static void unRegSignal();
  //讯取配置文件启动配置的进程
  void run();
  //向看门狗发送消息
  void sendWatchDog();
  ~xwatchdog() {}

 private:
  handy::TimerId addTask(int64_t milli, const handy::Task &task,
                         int64_t interval = 0);
  int watchDog;
  handy::EventBase base_;
};
#endif  // XBOARD_WATCHDOG_H

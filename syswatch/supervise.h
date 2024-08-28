//
// Created by chenjiachuan on 2019/8/14.
//
#ifndef XBOARD_SUPERVISE_H
#define XBOARD_SUPERVISE_H

#include <signal.h>
#include <unistd.h>

#include <cinatra.hpp>
#include <memory>
#include <string>

#include "INIReader.h"
#include "message.h"
#include "process.h"

class supervise {
 public:
  //处理命令行消息
  void parseCommandLine(int argc, char **args);
  //注册信号
  void regSignal();
  //注销信号
  static void unRegSignal();
  //讯取配置文件启动配置的进程
  void run(int argc, char **argv);
  //监控所有的子进程
  void wait();
  //心跳监控功能，自监控保活
  void keepAlive();
  //安键功能
  void recovery();
  //根据xbroad的存在确定灯是不是亮的
  void stateLed();
  // 检测CPU、内存
  void detectLoad();
  void usage();
  void loopWaitAll();
  //客户端模式显示
  void cUsage();
  message *getMsg() { return &msg; }
  supervise() { cli_ = cinatra::client_factory::instance().new_client(); }
  ~supervise() {
  }

 private:
  int getRandom();
  message msg;
  int watchDog;
  int eventFD;
  int ledFD;
  std::string storePath_;
  long coreNums;
  double loadThreshold;
  std::shared_ptr<cinatra::http_client> cli_;
};
#endif  // XBOARD_SUPERVISE_H

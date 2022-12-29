#pragma once

#include <array>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

//#include "board.h"
#include "iec61850_board.h"

class Threadscheduler {
 private:
  // std::thread recover;  //重连线程

  std::atomic<bool> disposed_ = false;  //本对象是否要销毁
  std::mutex mtx_thread_;
  std::atomic<int> concurrency_ = 0;     //并发数量
  std::array<std::thread, 64> threads_;  //一个Agent下最大支持64个线程
  IEC61850Agent& agent_;

 public:
  Threadscheduler(IEC61850Agent& agent);
  ~Threadscheduler();

  int Concurrency(int num, const std::string& flag);  //设置并发的线程数量
  //执行函数(线程id，命令起始位置，命令条数)

  int Work(int id, int cmdIdx, int cmdNum, std::string flag);
};
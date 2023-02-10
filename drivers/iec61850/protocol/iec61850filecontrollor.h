//
// Created by QT-20210609 on 2022/4/28.
//

#ifndef LIBIEC61850_IEC61850FILECONTROLLOR_H
#define LIBIEC61850_IEC61850FILECONTROLLOR_H

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include "iec61850Interface.h"
#include "iec61850basebusiness.h"
#include "iec61850controllor.h"
#include "libiec61850/iec61850_client.h"
#include "tarball.h"

class IEC61850Agent;
class IEC61850Board;
class IEC61850Model;

class iec61850comtrade {
 public:
  std::unordered_map<std::string, std::string>
      key_path;  // key:后缀 value:文件名
  int count = 0;
};

class IEC61850FileControllor : public IEC61850baseBusiness {
 private:
  std::mutex blobtimeFileLock;

 public:
  std::string localDirectoryPath;  //录播文件本地存储地址
  std::string destiDirectoryPath;  //录播文件获取地址
  uint32_t limit_interval = 5000;
  long long lastTime = 0;  //上次录波的时间
  long long maxTimestamp;
  std::unordered_map<std::string, iec61850comtrade> comtradePool;

  bool run;

  // std::thread fileCollector;

  IEC61850FileControllor(std::shared_ptr<IEC61850Model> model);
  ~IEC61850FileControllor();

  bool start() override;
  bool exit() override;
  bool collect() override;
  bool restart() override;

  //读最新一次录波文件的时间
  long long GetLastBlobTime(std::string& board_id);
  //设置最新一次录波文件时间
  void SetLastBlobTime(std::string board_id, long long t);
  int64_t getMillisecondTimeNow();

  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);
};

#endif  // LIBIEC61850_IEC61850FILECONTROLLOR_H

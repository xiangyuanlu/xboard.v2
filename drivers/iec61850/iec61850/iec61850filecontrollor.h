//
// Created by QT-20210609 on 2022/4/28.
//

#ifndef LIBIEC61850_IEC61850FILECONTROLLOR_H
#define LIBIEC61850_IEC61850FILECONTROLLOR_H

#include <stdio.h>
#include <stdlib.h>

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include "iec61850_client.h"
#include "tarball.h"

class iec61850model;  //先导入

class iec61850comtrade {
  public:
  std::unordered_map<std::string, std::string> key_path;
  int count = 0;
};

class iec61850filecontrollor {
  public:
  std::string localDirectoryPath;
  std::string destiDirectoryPath;
  uint32_t limit_interval;
  long long maxTimestamp;
  std::unordered_map<std::string, iec61850comtrade> comtradePool;

  iec61850model* model;
  std::thread trapThread;

  iec61850filecontrollor(iec61850model* model);
  ~iec61850filecontrollor();

  void Connect(std::string localDirectoryPath, std::string destiDirectoryPath);

  void trap();
  void startTrap();
};

#endif  // LIBIEC61850_IEC61850FILECONTROLLOR_H

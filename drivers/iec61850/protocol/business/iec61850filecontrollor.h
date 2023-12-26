//
// Created by QT-20210609 on 2022/4/28.
//

#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include "../iec61850Interface.h"
#include "../tarball.h"
#include "iec61850_client.h"
#include "iec61850basebusiness.h"
#include "iec61850controllor.h"

class IEC61850Agent;
class IEC61850Board;
class IEC61850Model;

class iec61850comtrade {
 public:
  std::unordered_map<std::string, std::string>
      key_path;  // key:后缀 value:文件名
  int count = 0;
};

enum FileNameTime {
  year = 1,
  month = 2,
  day = 3,
  hour = 4,
  minute = 5,
  second = 6,
  millisecond = 7
};

class IEC61850FileControllor : public IEC61850baseBusiness {
 private:
  std::mutex blobtimeFileLock;
  std::string blobFileRule = "vamp_%dd-%mm-%yyyy_%hh-%MM-%ss";  //录波文件命名规则
  std::vector<std::string> originFileRules;                     //原始命名规则
  std::vector<std::string> processedFileRules;                  //预处理后的命名规则

  //录波文件命名规则与其对应的年月日时分秒顺序，例子：<"vamp_%2d-%2d-%4d_%2d-%2d-%2d","日月年时分秒">
  std::vector<std::pair<std::string, std::vector<std::pair<std::string_view, size_t>>>> fileRulesAndOrders;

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
  bool pushBlob(const std::string& key, const iec61850comtrade& comtrade);

  //预处理
  void preprocess();

  int64_t getTimestampOfFile(const std::string& fileName);
  int64_t getTimestampFromName(const std::string& fileName, const std::string& nameRule,
                               std::vector<std::pair<std::string_view, size_t>>& timeOrder);
  std::pair<std::string, std::vector<std::pair<std::string_view, size_t>>>
  preprocessFileNameRule(const std::string& nameRule);
  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);
};

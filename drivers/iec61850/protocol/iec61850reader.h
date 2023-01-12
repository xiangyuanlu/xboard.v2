//
// Created by a on 2022/5/22.
//
#ifndef LIBIEC61850_IEC61850READER_H
#define LIBIEC61850_IEC61850READER_H

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

//#include "libiec61850/iec61850_client.h"
#include "board.h"
#include "iec61850Interface.h"
#include "iec61850basebusiness.h"

class IEC61850Agent;
class IEC61850Board;
class IEC61850model;

class IEC61850reader : public IEC61850baseBusiness {
 private:
  // std::shared_ptr<std::vector<std::string>> refs;     //遥测量ref
  // std::thread readCollector;
  uint32_t interval_ms = 1000;
  int64_t lastTime = 0;  //上一次执行读的时间；
  bool run;

 public:
  IEC61850reader(IEC61850model* model);
  ~IEC61850reader();

  bool readoperate();
  void PushCommunicationError(enum XbrotherStatus status);
  int64_t getMillisecondTimeNow();

  bool start() override;
  bool exit() override;
  bool collect() override;
  bool restart() override;

  static std::pair<std::string, iec61850::IBusiness*> build(
      IEC61850Board* board);
};

#endif

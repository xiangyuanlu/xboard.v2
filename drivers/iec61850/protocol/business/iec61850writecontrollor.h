//
// Created by a on 2022/5/22.
//
#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

//#include "libiec61850/iec61850_client.h"
#include "iec61850basebusiness.h"

class IEC61850Agent;
class IEC61850Board;
class IEC61850Model;

class IEC61850WriteController : public IEC61850baseBusiness {
 public:
  IEC61850WriteController(std::shared_ptr<IEC61850Model> model);
  ~IEC61850WriteController();

  bool writeOperate(std::string& ref, float inVal);
  bool writeOperate(std::string& ref, sMmsValue* inVal);

  virtual bool start() override;
  virtual bool exit() override;

  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);
};

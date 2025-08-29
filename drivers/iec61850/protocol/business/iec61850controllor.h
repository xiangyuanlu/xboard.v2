//
// Created by a on 2022/5/22.
//

#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include "iec61850_client.h"
#include "iec61850basebusiness.h"

class IEC61850Agent;
class IEC61850Board;
class IEC61850Model;

class IEC61850Controller : public IEC61850baseBusiness {
 private:
  std::mutex controlPool_mu;                                         // protect following
  std::unordered_map<std::string, ControlObjectClient> controlPool;  // ControlObjectClient是指针

  ControlObjectClient getControlObject(std::string& ref);

 public:
  IEC61850Controller(std::shared_ptr<IEC61850Model> model);
  ~IEC61850Controller();

  bool select(std::string& ref, bool inVal, const std::string& id);
  bool select(std::string& ref, sMmsValue* inVal, const std::string& id);
  bool select(std::string& ref, const std::string& id);

  bool operate(std::string& ref, bool inVal, const std::string& id);
  bool operate(std::string& ref, sMmsValue* inVal, const std::string& id);

  bool cancel(std::string& ref, const std::string& id);

  virtual bool start() override;
  virtual bool exit() override;
  virtual bool restart() override;

  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);
};

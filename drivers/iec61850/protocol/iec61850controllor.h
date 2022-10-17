//
// Created by a on 2022/5/22.
//

#ifndef LIBIEC61850_IEC61850CONTROLLER_H
#define LIBIEC61850_IEC61850CONTROLLER_H

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include "iec61850basebusiness.h"
#include "libiec61850/iec61850_client.h"

class IEC61850Agent;
class IEC61850Board;
class iec61850model;

class iec61850controller : public iec61850baseBusiness {
  std::mutex controlPool_mu;  // protect following
  std::unordered_map<std::string, sControlObjectClient*> controlPool;

  ControlObjectClient getControlObject(std::string& ref);

 public:
  iec61850controller(iec61850model* model);
  ~iec61850controller();

  bool select(std::string& ref, bool inVal);
  bool select(std::string& ref, sMmsValue* inVal);
  bool select(std::string& ref);

  bool operate(std::string& ref, bool inVal);
  bool operate(std::string& ref, sMmsValue* inVal);

  bool cancel(std::string& ref);

  // void Protect();

  virtual bool start() override;
  virtual bool exit() override;
  virtual bool restart() override;

  static std::pair<std::string, iec61850::IBusiness*> build(
      IEC61850Board* board);
};

#endif  // LIBIEC61850_IEC61850CONTROLLER_H

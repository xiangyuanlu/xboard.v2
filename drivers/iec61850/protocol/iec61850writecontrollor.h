//
// Created by a on 2022/5/22.
//
#ifndef LIBIEC61850_IEC61850WRITECONTROLLER_H
#define LIBIEC61850_IEC61850WRITECONTROLLER_H

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

//#include "libiec61850/iec61850_client.h"
#include "iec61850basebusiness.h"

class IEC61850Agent;
class IEC61850Board;
class iec61850model;

class iec61850writecontroller : public iec61850baseBusiness {
 public:
  iec61850writecontroller(iec61850model* model);
  ~iec61850writecontroller();

  bool writeoperate(std::string& ref, float inVal);
  bool writeoperate(std::string& ref, sMmsValue* inVal);

  virtual bool start() override;
  virtual bool exit() override;

  static std::pair<std::string, iec61850::IBusiness*> build(
      IEC61850Board* board);
};

#endif

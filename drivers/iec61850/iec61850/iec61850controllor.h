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

#include "iec61850_client.h"

class iec61850model;  //先导入

class iec61850controller {
  private:
  iec61850model* model;
  std::mutex controlPool_mu;  // protect following
  std::unordered_map<std::string, sControlObjectClient*> controlPool;
  std::thread ControlProtector;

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

  void startTrap();

  void Protect();
};

// bool iec61850controller::select(std::string& ref, bool inVal, IedConnection connection){
//    ControlObjectClient control = ControlObjectClient_create(ref.c_str(), connection);
//    MmsValue* ctlVal = MmsValue_newBoolean(inVal);
//    bool out = ControlObjectClient_selectWithValue(control, ctlVal);
//    MmsValue_delete(ctlVal);
//    ControlObjectClient_destroy(control);
//    return out;
//}

#endif  // LIBIEC61850_IEC61850CONTROLLER_H

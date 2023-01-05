//
// Created by a on 2022/5/22.
//

#include "iec61850controllor.h"

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"

IEC61850controller::IEC61850controller(IEC61850model *model) {
  this->model = model;
}

IEC61850controller::~IEC61850controller() {}

bool IEC61850controller::select(std::string &ref, bool inVal) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  MmsValue *ctlVal = MmsValue_newBoolean(inVal);
  bool out = ControlObjectClient_selectWithValue(control, ctlVal);
  MmsValue_delete(ctlVal);
  return out;
}

bool IEC61850controller::select(std::string &ref, sMmsValue *inVal) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  if (control == NULL) {
    return false;
  }
  return ControlObjectClient_selectWithValue(control, inVal);
}

bool IEC61850controller::select(std::string &ref) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  if (control == NULL) {
    return false;
  }
  return ControlObjectClient_select(control);
}

bool IEC61850controller::operate(std::string &ref, bool inVal) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  if (control == NULL) {
    return false;
  }
  MmsValue *ctlVal = MmsValue_newBoolean(inVal);
  bool out = ControlObjectClient_operate(control, ctlVal, 0);
  MmsValue_delete(ctlVal);
  return out;
}

bool IEC61850controller::operate(std::string &ref, sMmsValue *inVal) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  if (control == NULL) {
    return false;
  }
  return ControlObjectClient_operate(control, inVal, 0);
}

bool IEC61850controller::cancel(std::string &ref) {
  ControlObjectClient control =
      ControlObjectClient_create(ref.c_str(), model->GetConnection());
  if (control == NULL) {
    return false;
  }
  ControlObjectClient_cancel(control);
  return true;
}

bool IEC61850controller::start() {
  Info("board {} controller start", model->board->board_info_->resource_id);
  return true;
}

bool IEC61850controller::exit() { return true; }
bool IEC61850controller::restart() {
  controlPool.clear();
  return true;
}

ControlObjectClient IEC61850controller::getControlObject(std::string &ref) {
  ControlObjectClient control;
  std::lock_guard<std::mutex> mu(controlPool_mu);
  auto iter = controlPool.find(ref);
  if (iter == controlPool.end()) {
    control = ControlObjectClient_create(ref.c_str(), model->GetConnection());
    controlPool[ref] = control;
  } else {
    control = iter->second;
  }
  return control;
}

std::pair<std::string, iec61850::IBusiness *> IEC61850controller::build(
    IEC61850Board *board) {
  auto controller = new IEC61850controller(board->model.get());
  return std::pair<std::string, iec61850::IBusiness *>("controller",
                                                       controller);
}

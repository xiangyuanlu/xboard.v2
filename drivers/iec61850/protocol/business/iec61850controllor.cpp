//
// Created by a on 2022/5/22.
//

#include "iec61850controllor.h"

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"

IEC61850Controller::IEC61850Controller(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
}

IEC61850Controller::~IEC61850Controller() {
  auto iter = controlPool.begin();
  while (iter != controlPool.end()) {
    if (iter->second != nullptr) {
      ControlObjectClient_destroy(iter->second);
      iter->second = nullptr;
    }
    iter = controlPool.erase(iter);
  }
  controlPool.clear();
}

bool IEC61850Controller::select(std::string &ref, bool inVal,
                                const std::string &id = "") {
  ControlObjectClient control = getControlObject(ref);
  if (id.empty()) {
    ControlObjectClient_setOrigin(control, NULL, 3);
  } else {
    ControlObjectClient_setOrigin(control, id.c_str(), 3);
  }
  // 设置值
  MmsValue *ctlVal = MmsValue_newBoolean(inVal);
  bool out = ControlObjectClient_selectWithValue(control, ctlVal);
  MmsValue_delete(ctlVal);
  return out;
}

bool IEC61850Controller::select(std::string &ref, sMmsValue *inVal,
                                const std::string &id = "") {
  ControlObjectClient control = getControlObject(ref);
  if (id.empty()) {
    ControlObjectClient_setOrigin(control, NULL, 3);
  } else {
    ControlObjectClient_setOrigin(control, id.c_str(), 3);
  }
  // 设置值
  if (control == nullptr) {
    return false;
  }
  return ControlObjectClient_selectWithValue(control, inVal);
}

bool IEC61850Controller::select(std::string &ref, const std::string &id = "") {
  ControlObjectClient control = getControlObject(ref);
  if (id.empty()) {
    ControlObjectClient_setOrigin(control, NULL, 3);
  } else {
    ControlObjectClient_setOrigin(control, id.c_str(), 3);
  }
  // 设置值
  if (control == nullptr) {
    return false;
  }
  return ControlObjectClient_select(control);
}

bool IEC61850Controller::operate(std::string &ref, bool inVal,
                                 const std::string &id = "") {
  auto temModel = model.lock();
  if (temModel != nullptr && temModel->conn->available()) {
    ControlObjectClient control = getControlObject(ref);
    if (id.empty()) {
      ControlObjectClient_setOrigin(control, NULL, 3);
    } else {
      ControlObjectClient_setOrigin(control, id.c_str(), 3);
    }
    // 设置值
    if (control == nullptr) {
      return false;
    }
    MmsValue *ctlVal = MmsValue_newBoolean(inVal);
    bool out = ControlObjectClient_operate(control, ctlVal, 0);
    MmsValue_delete(ctlVal);
    if (!out)
      Info("board {} control ref: {} failed ,control val {}", temModel->board.lock()->board_info_->resource_id, ref, inVal);

    return out;
  } else {
    Info("control failed,connect is unavailable");
    return false;
  }
}

bool IEC61850Controller::operate(std::string &ref, sMmsValue *inVal,
                                 const std::string &id = "") {
  auto temModel = model.lock();
  if (temModel != nullptr && temModel->conn->available()) {
    ControlObjectClient control = getControlObject(ref);
    if (id.empty()) {
      ControlObjectClient_setOrigin(control, NULL, 3);
    } else {
      ControlObjectClient_setOrigin(control, id.c_str(), 3);
    }
    // 设置值
    if (control == nullptr) {
      return false;
    }
    bool res = ControlObjectClient_operate(control, inVal, 0);
    if (!res)
      Info("board {} control ref: {} failed ,control val {}", temModel->board.lock()->board_info_->resource_id, ref, MmsValue_getBoolean(inVal));
    return res;
  } else {
    Info("control failed,connect is unavailable");
    return false;
  }
}

bool IEC61850Controller::cancel(std::string &ref, const std::string &id = "") {
  auto temModel = model.lock();
  if (temModel != nullptr) {
    ControlObjectClient control =
        ControlObjectClient_create(ref.c_str(), temModel->GetConnection());
    if (id.empty()) {
      ControlObjectClient_setOrigin(control, NULL, 3);
    } else {
      ControlObjectClient_setOrigin(control, id.c_str(), 3);
    }
    if (control == nullptr) {
      return false;
    }
    ControlObjectClient_cancel(control);
    return true;
  } else {
    return false;
  }
}

bool IEC61850Controller::start() {
  return true;
}

bool IEC61850Controller::exit() {
  auto iter = controlPool.begin();
  while (iter != controlPool.end()) {
    if (iter->second != nullptr) {
      ControlObjectClient_destroy(iter->second);
      iter->second = nullptr;
    }
    iter = controlPool.erase(iter);
  }
  controlPool.clear();
  return true;
}
bool IEC61850Controller::restart() {
  exit();
  return true;
}

ControlObjectClient IEC61850Controller::getControlObject(std::string &ref) {
  std::lock_guard<std::mutex> mu(controlPool_mu);
  auto temModel = this->model.lock();
  if (temModel == nullptr) return nullptr;
  ControlObjectClient control = nullptr;
  auto iter = controlPool.find(ref);
  if (iter == controlPool.end()) {
    control =
        ControlObjectClient_create(ref.c_str(), temModel->GetConnection());
    if (control != nullptr) {
      controlPool[ref] = control;
    }
  } else {
    control = iter->second;
  }
  return control;
}

std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> IEC61850Controller::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  std::shared_ptr<IEC61850Controller> controller =
      std::make_shared<IEC61850Controller>(iec61850Board->model);
  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>(
      "controller", controller);
}

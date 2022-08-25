//
// Created by a on 2022/5/22.
//

#include "iec61850controllor.h"

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"

iec61850controller::iec61850controller(iec61850model *model) { this->model = model; }

iec61850controller::~iec61850controller() {}

bool iec61850controller::select(std::string &ref, bool inVal) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  MmsValue *ctlVal = MmsValue_newBoolean(inVal);
  bool out = ControlObjectClient_selectWithValue(control, ctlVal);
  MmsValue_delete(ctlVal);
  return out;
}

bool iec61850controller::select(std::string &ref, sMmsValue *inVal) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  if (control == NULL) {
    return false;
  }
  return ControlObjectClient_selectWithValue(control, inVal);
}

bool iec61850controller::select(std::string &ref) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  if (control == NULL) {
    return false;
  }
  return ControlObjectClient_select(control);
}

bool iec61850controller::operate(std::string &ref, bool inVal) {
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

bool iec61850controller::operate(std::string &ref, sMmsValue *inVal) {
  ControlObjectClient control = getControlObject(ref);
  // 设置值
  if (control == NULL) {
    return false;
  }
  return ControlObjectClient_operate(control, inVal, 0);
}

bool iec61850controller::cancel(std::string &ref) {
  ControlObjectClient control = getControlObject(ref);
  if (control == NULL) {
    return false;
  }
  ControlObjectClient_cancel(control);
  return true;
}

bool iec61850controller::start() {
  ControlProtector = std::thread(&iec61850controller::Protect, this);
  return true;
}

bool iec61850controller::exit() {
  {
    std::lock_guard<std::mutex> mu(controlPool_mu);
    for (auto &control : controlPool) {
      ControlObjectClient_destroy(control.second);
    }
    controlPool.clear();
  }

  if (ControlProtector.joinable()) ControlProtector.join();
  return true;
}

void iec61850controller::Protect() {
  std::this_thread::sleep_for(std::chrono::seconds(1));
  while (1) {
    {
      std::unique_lock<std::mutex> lock(this->model->conn->mu_cv);
      this->model->conn->cv.wait(lock);  // 收到通知信息后，应先判断死亡
      if (this->model->conn->getTerminalFlag() == 0) {
        std::cout << "control protecter exit" << std::endl;
        return;
      }
    }

    std::lock_guard<std::mutex> mu(controlPool_mu);
    for (auto &control : controlPool) {
      ControlObjectClient_destroy(control.second);
    }
    controlPool.clear();
  }
}

ControlObjectClient iec61850controller::getControlObject(std::string &ref) {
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

std::pair<std::string, iec61850::IBusiness *> iec61850controller::build(IEC61850Board *board) {
  auto controller = new iec61850controller(board->model.get());
  return std::pair<std::string, iec61850::IBusiness *>("controller", controller);
}

//
// Created by QT-20210609 on 2022/4/19.
//

#include "iec61850reportpool.h"

#include "iec61850model.h"

iec61850reportpool::iec61850reportpool(iec61850model* model) {
  this->model = model;
  this->instance = model->instance;
}

void iec61850reportpool::startTrap() { ReportProtector = std::thread(&iec61850reportpool::Protect, this); }

IedClientError iec61850reportpool::AddReportFromRef(std::string& ref) {
  if (Pool.find(ref) != Pool.end()) {  //找到已有
    return IED_ERROR_OK;
  }
  this->Pool.emplace(std::piecewise_construct, std::forward_as_tuple(ref), std::forward_as_tuple(ref, this->model));
  return IED_ERROR_OK;
}

iec61850reportpool::~iec61850reportpool() {
  std::cout << "exit report pool" << std::endl;
  Pool.clear();
  if (ReportProtector.joinable()) ReportProtector.join();
}

IedClientError iec61850reportpool::EnableAll() {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    error = iter->second.Enable();
    if (error != IED_ERROR_OK) {
      return error;
    }
  }
  return IED_ERROR_OK;
}

IedClientError iec61850reportpool::GIALL() {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    iter->second.GI();
  }
  return IED_ERROR_OK;
}

IedClientError iec61850reportpool::InstallAll(ReportCallbackFunction Func, void* parameter) {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    error = iter->second.Install(Func, parameter);
    if (error != IED_ERROR_OK) {
      return error;
    }
  }
  return IED_ERROR_OK;
}

void iec61850reportpool::Protect() {
  std::this_thread::sleep_for(std::chrono::seconds(1));
  while (1) {
    std::unique_lock<std::mutex> lock(this->model->conn.mu_cv);

    this->model->conn.cv.wait(lock);  // 收到通知信息后，应先判断死亡，显然，一个model只有一个conn和一个report pool，conn死，reportpools也死
    if (this->model->conn.getTerminalFlag() == 0) {
      std::cout << "report pool protecter exit" << std::endl;
      lock.unlock();
      return;
    }

    lock.unlock();
    for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
      auto& report = iter->second;
      IedClientError error;

      std::cout << "usable = " << (IedConnection_getState(this->model->GetConnection()) == IED_STATE_CONNECTED) << "\n" << std::endl;
      std::cout << this->model->conn.RunningIP << std::endl;
      //            iter->second.Disable();
      if (iter->second.ref.find("BR") != std::string::npos) {
        iter->second.SetCurrentEntryId(iter->second.mms_entryid);
      }
      iter->second.Enable();
    }
  }
}

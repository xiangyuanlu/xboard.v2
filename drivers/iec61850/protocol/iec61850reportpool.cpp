//
// Created by QT-20210609 on 2022/4/19.
//

#include "iec61850reportpool.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "board.h"
#include "libiec61850/iec61850_client.h"
#include "iec61850model.h"
#include "spot_value_manager.h"

iec61850reportpool::iec61850reportpool(iec61850model* model) {
  this->model = model;
  this->instance = model->instance;
}

bool iec61850reportpool::start() {
  ReportProtector = std::thread(&iec61850reportpool::Protect, this);
  // 业务逻辑
  ReportCollector = std::thread([this]() {
    while (1) {
      {
        // 1. 等待internal，如果模型死亡，会立即退出
        std::unique_lock<std::mutex> lock(this->model->conn->mu_cv);
        this->model->conn->cv.wait_for(lock, std::chrono::milliseconds(this->interval_ms));
        if (this->model->conn->getTerminalFlag() == 0) {
          std::cout << "report GI exit" << std::endl;
          return;
        }
      }
      if (this->getBoardStatus() == XbrotherStatus::StopCollect) continue;
      if (!this->model->conn->available()) continue;
      // 2. 总召
      this->GIALL();
    }
  });
  return true;
}

bool iec61850reportpool::exit() {
  std::cout << "exit report pool" << std::endl;
  Pool.clear();
  if (ReportCollector.joinable()) ReportCollector.join();
  if (ReportProtector.joinable()) ReportProtector.join();
  return true;
}

IedClientError iec61850reportpool::AddReportFromRef(std::string& ref) {
  if (Pool.find(ref) != Pool.end()) {  //找到已有
    return IED_ERROR_OK;
  }
  auto report = std::make_shared<ReportController>(ref, model);
  this->Pool[ref] = report;
  return IED_ERROR_OK;
}

iec61850reportpool::~iec61850reportpool() {}

IedClientError iec61850reportpool::EnableAll() {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    error = iter->second->Enable();
    if (error != IED_ERROR_OK) {
      return error;
    }
  }
  return IED_ERROR_OK;
}

IedClientError iec61850reportpool::GIALL() {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    // std::this_thread::sleep_for(std::chrono::milliseconds(100));
    error = iter->second->GI();
    if (error != IED_ERROR_OK) {
      std::cout << "gi err = " << error << std::endl;
    }
  }
  return IED_ERROR_OK;
}

IedClientError iec61850reportpool::InstallAll(ReportCallbackFunction Func, void* parameter) {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    error = iter->second->Install(Func, parameter);
    if (error != IED_ERROR_OK) {
      return error;
    }
  }
  return IED_ERROR_OK;
}

void reportCallbackFunction(void* parameter, ClientReport report) {
  auto reportcontroller = (ReportController*)parameter;
  auto board = reportcontroller->model->board;

  auto iec61850_board = static_cast<IEC61850Board*>(board);
  // std::shared_ptr<IEC61850Command> cmd = std::dynamic_pointer_cast<IEC61850Command>(board->read_commands_[0]);

  std::lock_guard<std::mutex> lg(iec61850_board->reportMap_mu);
  auto spot_list = iec61850_board->reportMap_.at(reportcontroller->refwithoutinstance);

  MmsValue* dataSetValues = ClientReport_getDataSetValues(report);

  int64_t unixTime;  // ms
  if (ClientReport_hasTimestamp(report)) {
    unixTime = ClientReport_getTimestamp(report);
    unixTime += 8 * 60 * 60 * 1000;
  }

  std::vector<SpotValue> valList;
  if (!dataSetValues) {
    return;
  }
  int i;
  for (i = 0; i < spot_list.size(); i++) {
    auto& spotinfo = spot_list[i];
    auto datasetIndex = std::stoi(spotinfo->valueIndex[0]);

    // if (ClientReport_getReasonForInclusion(report, datasetIndex) == IEC61850_REASON_NOT_INCLUDED) {
    //   continue;
    // }
    char valBuffer[500];
    sprintf(valBuffer, "no value");
    MmsValue* rawValue = MmsValue_getElement(dataSetValues, datasetIndex);
    if (rawValue) {
      std::string val_str = "";
      auto value = rawValue;
      // 解层次
      if (spotinfo->valueType != "unknown") {
        auto& index = spotinfo->valueIndex;
        auto iter = index.begin();
        for (iter++; iter != index.end(); iter++) {
          value = MmsValue_getElement(value, std::atoi(iter->c_str()));
          if (value == NULL) break;
        }
      }

      if (value == NULL) {
        Fatal("failed to deal with level");
        continue;
      }

      char buffer[500];
      uint32_t bufferSize = 500;
      switch (MmsValue_getType(value)) {
        case MMS_STRUCTURE:
        case MMS_ARRAY: {
          MmsValue_printToBuffer(value, valBuffer, 500);
          val_str = std::string(valBuffer);  //这里直接把所有信息扔上来，不仅仅取数据信息
        } break;
        case MMS_BIT_STRING: {
          int size = MmsValue_getBitStringSize(value);
          if (size > bufferSize) {
            memset(buffer, 0, bufferSize);
            break;
          }
          uint64_t bufint = 0;
          for (int ii = 0; ii < size; ii++) {
            bufint = bufint * 2;
            if (MmsValue_getBitStringBit(value, ii)) bufint += 1;
          }
          val_str = std::to_string(bufint);
        } break;

        case MMS_BOOLEAN:
          val_str = std::string(std::to_string(MmsValue_getBoolean(value)));
          break;

        case MMS_FLOAT:
          val_str = std::string(std::to_string(MmsValue_toFloat(value)));
          break;

        case MMS_INTEGER:
          val_str = std::string(std::to_string(MmsValue_toInt64(value)));
          break;

        case MMS_UNSIGNED:
          val_str = std::string(std::to_string(MmsValue_toUint32(value)));
          break;
      }

      // if (value == NULL) {
      //   MmsValue_printToBuffer(value, valBuffer, 500);
      //   val_str = std::string(valBuffer);
      // } else if (spotinfo->valueType == "default") {
      //   MmsValue_printToBuffer(value, valBuffer, 500);
      //   val_str = std::string(valBuffer);  //这里直接把所有信息扔上来，不仅仅取数据信息
      // } else if (spotinfo->valueType == "float") {
      //   val_str = std::string(std::to_string(MmsValue_toFloat(value)));
      // } else if (spotinfo->valueType == "bool") {
      //   val_str = std::string(std::to_string(MmsValue_getBoolean(value)));
      // } else if (spotinfo->valueType == "int") {
      //   val_str = std::string(std::to_string(MmsValue_toInt64(value)));
      // } else if (spotinfo->valueType == "bit_string") {
      //   // int bufPos = 0;
      //   // int size = MmsValue_getBitStringSize(value);
      //   // for (int ii = 0; ii < size; ii++) {
      //   //   if (MmsValue_getBitStringBit(value, ii))
      //   //     valBuffer[bufPos++] = '1';
      //   //   else
      //   //     valBuffer[bufPos++] = '0';
      //   // }
      //   // valBuffer[bufPos] = 0;
      //   // val_str = std::string(valBuffer);
      //   uint64_t bufint = 0;
      //   int size = MmsValue_getBitStringSize(value);
      //   for (int ii = 0; ii < size; ii++) {
      //     bufint = bufint * 2;
      //     if (MmsValue_getBitStringBit(value, ii)) bufint += 1;
      //   }
      //   val_str = std::to_string(bufint);
      // } else {
      // MmsValue_printToBuffer(value, valBuffer, 500);
      //   val_str = std::string(valBuffer);  //这里直接把所有信息扔上来，不仅仅取数据信息
      // }

      valList.emplace_back(spotinfo->id, spotinfo->resource_id, val_str, XbrotherStatus::Normal, unixTime / 1000, ClientReport_getReasonForInclusion(report, i),
                           unixTime);
      // MmsValue_delete(rawValue);
    }
  }
  SpotValue brdVal;
  brdVal.resource_id = board->board_info_->resource_id;
  brdVal.status = iec61850_board->iec61850status_;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = unixTime / 1000;
  SpotValueManager::Instance().AddValue(brdVal, valList);
}

void iec61850reportpool::Protect() {
  std::this_thread::sleep_for(std::chrono::seconds(1));
  while (1) {
    {
      std::unique_lock<std::mutex> lock(this->model->conn->mu_cv);

      this->model->conn->cv.wait(lock);
      if (this->model->conn->getTerminalFlag() == 0) {
        std::cout << "report pool protecter exit" << std::endl;
        return;
      }
    }

    for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
      auto& report = iter->second;
      IedClientError error;

      std::cout << "usable = " << (IedConnection_getState(this->model->GetConnection()) == IED_STATE_CONNECTED) << std::endl;
      std::cout << this->model->conn->GetRunningIP() << std::endl;
      //            iter->second->Disable();
      // if (iter->second->ref.find("BR") != std::string::npos) {
      //   iter->second->SetCurrentEntryId(iter->second->mms_entryid);
      // }
      error = report->connect();

      report->SetTrgOps(TRG_OPT_ALL);
      report->Enable();
      report->Install(reportCallbackFunction, report.get());
      report->Send(RCB_ELEMENT_RPT_ENA);
    }
  }
}

std::pair<std::string, iec61850::IBusiness*> iec61850reportpool::build(IEC61850Board* board) {
  auto reportpool = new iec61850reportpool(board->model.get());
  if (board->model->GetConnection() == nullptr) {
    return std::pair<std::string, iec61850::IBusiness*>("reportPool", reportpool);
  }
  for (auto& reportItem : board->reportMap_) {
    auto reportref = reportItem.first;
    // std::cout << reportref << std::endl;
    reportpool->AddReportFromRef(reportref);
    auto& report = reportpool->Pool[reportref];
    report->SetTrgOps(TRG_OPT_ALL);
  }

  for (auto& report : reportpool->Pool) {
    std::cout << report.first << std::endl;
    std::cout << report.second->datasetRef << std::endl;
    report.second->Enable();
  }

  for (auto& report : reportpool->Pool) {
    report.second->Install(reportCallbackFunction, report.second.get());
  }

  reportpool->interval_ms = board->board_info_->limit_interval;
  return std::pair<std::string, iec61850::IBusiness*>("reportPool", reportpool);
}
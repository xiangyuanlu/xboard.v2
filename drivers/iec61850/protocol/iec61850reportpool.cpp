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
#include "iec61850model.h"
#include "libiec61850/iec61850_client.h"
#include "spot_value_manager.h"

IEC61850reportpool::IEC61850reportpool(IEC61850model* model) {
  this->model = model;
  this->instance = model->instance;
  this->timezone = model->timezone_;
}

bool IEC61850reportpool::start() {
  bool flag = false;
  if (model->conn->available()) {
    flag = restart();
    Info("board {} reportpool start {} ",
         model->board->board_info_->resource_id, flag);
  }

  return flag;
}

bool IEC61850reportpool::exit() {
  std::cout << "exit report pool" << std::endl;
  Pool.clear();
  run = false;
  return true;
}

IedClientError IEC61850reportpool::AddReportFromRef(std::string& ref) {
  if (Pool.find(ref) != Pool.end()) {  //找到已有
    return IED_ERROR_OK;
  }
  auto report = std::make_shared<ReportController>(ref, model);
  this->Pool[ref] = report;
  return IED_ERROR_OK;
}

IEC61850reportpool::~IEC61850reportpool() {}

IedClientError IEC61850reportpool::EnableAll() {
  IedClientError error;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    error = iter->second->Enable();
    if (error != IED_ERROR_OK) {
      return error;
    }
  }
  return IED_ERROR_OK;
}

IedClientError IEC61850reportpool::GIALL() {
  IedClientError error;
  // std::cout << "GIALL start" << std::endl;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    error = iter->second->GI();
    if (error != IED_ERROR_OK) {
      std::cout << "gi err = " << error << std::endl;
      Error("IEC61850:Board {}   report {} GI err  {}",
            this->model->board->board_info_->resource_id, iter->second->ref,
            error);
    }
  }
  // std::cout << "GIALL over" << std::endl;
  return IED_ERROR_OK;
}

IedClientError IEC61850reportpool::InstallAll(ReportCallbackFunction Func,
                                              void* parameter) {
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
  // std::shared_ptr<IEC61850Command> cmd =
  // std::dynamic_pointer_cast<IEC61850Command>(board->read_commands_[0]);

  std::lock_guard<std::mutex> lg(iec61850_board->reportMap_mu);
  auto spot_list =
      iec61850_board->reportMap.at(reportcontroller->refwithoutinstance);
  auto& spotValue_list =
      iec61850_board->reportValueMap.at(reportcontroller->refwithoutinstance);

  MmsValue* dataSetValues = ClientReport_getDataSetValues(report);
  MmsValue* entryid = ClientReport_getEntryId(report);
  if (entryid != NULL) {
    reportcontroller->entryID = entryid;
  }
  if (entryid != NULL) {
    // std::cout << "entryID :  ";
    for (int i = 0; i < 8; i++) {
      reportcontroller->mms_entryid[i] =
          MmsValue_getOctetStringOctet(entryid, i);
      // std::cout << std::to_string(reportcontroller->mms_entryid[i]);
    }
    // std::cout << std::endl;
  }

  int64_t unixTime;  // ms
  int64_t unixTime_report = 0;

  if (ClientReport_hasTimestamp(report)) {
    unixTime_report = ClientReport_getTimestamp(report);
    unixTime_report -= 8 * 60 * 60 * 1000;
    if (!reportcontroller->model->timezone_.empty())
      unixTime_report +=
          std::stoi(reportcontroller->model->timezone_) * 60 * 60 * 1000;
    reportcontroller->lastRecieve = unixTime_report;
  }

  std::vector<SpotValue> valList;
  if (!dataSetValues) {
    return;
  }

  for (uint i = 0; i < spot_list.size(); i++) {
    auto& spotinfo = spot_list[i];
    auto datasetIndex = std::stoi(spotinfo->valueIndex[0]);

    // if (ClientReport_getReasonForInclusion(report, datasetIndex) ==
    // IEC61850_REASON_NOT_INCLUDED) {
    //   continue;
    // }

    char valBuffer[500];
    sprintf(valBuffer, "no value");
    MmsValue* rawValue = MmsValue_getElement(dataSetValues, datasetIndex);
    if (rawValue) {
      std::string val_str = "";
      MmsValue* value = rawValue;
      MmsValue* val_t = rawValue;
      MmsValue* val_quality = rawValue;

      if (spotinfo->valueType != "unknown") {
        // auto& index = spotinfo->valueIndex;
        //  auto iter = index.begin();
        //  for (iter++; iter != index.end(); iter++) {
        //    value = MmsValue_getElement(value, std::atoi(iter->c_str()));
        //    if (value == NULL) break;
        //    if (iter++ == index.end()) {
        //      val_t = MmsValue_getElement(value, std::atoi(iter->c_str()) +
        //      2);
        //    }
        //  }

        // 解值层次
        for (uint i = 1; i < spotinfo->valueIndex.size(); i++) {
          if (i == spotinfo->valueIndex.size() - 1) {
            val_t = MmsValue_getElement(
                value, std::atoi(spotinfo->valueIndex[i].c_str()) + 2);
          }
          value = MmsValue_getElement(
              value, std::atoi(spotinfo->valueIndex[i].c_str()));
          if (value == NULL) break;
        }

        if (value == NULL) {
          Fatal("board  {} resourceid {}  ref {} :failed to deal with level",
                iec61850_board->board_info_->resource_id, spotinfo->resource_id,
                spotinfo->ref);
          continue;
        }

        //解时间层次
        for (uint i = 1; i < spotinfo->timestampIndex.size(); i++) {
          val_t = MmsValue_getElement(
              val_t, std::atoi(spotinfo->timestampIndex[i].c_str()));
          if (val_t == NULL) break;
        }

        //解品质层次
        for (uint i = 1; i < spotinfo->qualityIndex.size(); i++) {
          val_quality = MmsValue_getElement(
              val_quality, std::atoi(spotinfo->qualityIndex[i].c_str()));
          if (val_quality == NULL) break;
        }

        //设置时间
        if (val_t != NULL && MmsValue_getType(val_t) == MMS_UTC_TIME) {
          unixTime = MmsValue_getUtcTimeInMs(val_t);
          if (unixTime == 0)
            unixTime = unixTime_report;
          else if (unixTime != 0 &&
                   !reportcontroller->model->timezone_.empty()) {
            unixTime -= 8 * 60 * 60 * 1000;
            unixTime +=
                std::stoi(reportcontroller->model->timezone_) * 60 * 60 * 1000;
            reportcontroller->lastRecieve = unixTime;
          }
        } else {
          unixTime = unixTime_report;
        }
        // std::cout << unixTime << std::endl;

        char buffer[500];
        uint32_t bufferSize = 500;
        switch (MmsValue_getType(value)) {
          case MMS_STRUCTURE:
          case MMS_ARRAY: {
            MmsValue_printToBuffer(value, valBuffer, 500);
            val_str = std::string(
                valBuffer);  //这里直接把所有信息扔上来，不仅仅取数据信息
          } break;
          case MMS_BIT_STRING: {
            int size = MmsValue_getBitStringSize(value);
            if (size > int(bufferSize)) {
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
          default:
            break;
        }

        // std::cout << "recieve value: " << spotinfo->resource_id << "    "
        //           << val_str << std::endl;
        valList.emplace_back(spotinfo->id, spotinfo->resource_id, val_str,
                             XbrotherStatus::Normal, unixTime / 1000,
                             ClientReport_getReasonForInclusion(report, i),
                             unixTime);
        spotinfo->lastValue_ = val_str;
        spotValue_list[i]->value = val_str;
        spotValue_list[i]->status = XbrotherStatus::Normal;
        spotValue_list[i]->timestamp = unixTime / 1000;
        spotValue_list[i]->time_ms = unixTime;
      }
      if (i != 0 && i % 100 == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
    }
    SpotValue brdVal;
    brdVal.resource_id = board->board_info_->resource_id;
    brdVal.status = iec61850_board->iec61850status_;
    brdVal.value = std::to_string((int)brdVal.status);
    brdVal.timestamp = unixTime_report / 1000;
    SpotValueManager::Instance().AddValue(brdVal, valList);
  }
}

void IEC61850reportpool::PushCommunicationError(enum XbrotherStatus status) {
  SpotValue brdVal;
  auto board = this->model->board;
  auto iec61850_board = static_cast<IEC61850Board*>(board);

  std::vector<SpotValue> val_vector;
  // int i = 0;
  int64_t lastTimeRev = 0;
  // for (auto& par : iec61850_board->reportMap) {
  //   auto report = Pool.find(par.first);
  //   if (report != Pool.end()) {
  //     lastTimeRev = report->second->lastRecieve;
  //   }
  //   for (auto& spot : par.second) {
  //     val_vector.emplace_back(spot->id, spot->resource_id, "-", status,
  //                             lastTimeRev / 1000, 0, lastTimeRev);
  //     if (i != 0 && i % 100 == 0) {
  //       std::this_thread::sleep_for(std::chrono::milliseconds(50));
  //     }
  //     i++;
  //   }
  // }
  for (auto& par : iec61850_board->reportValueMap) {
    auto report = Pool.find(par.first);
    if (report != Pool.end()) {
      lastTimeRev = report->second->lastRecieve;
    }
    for (auto& spot : par.second) {
      val_vector.emplace_back(spot->id, spot->resource_id, "-", status,
                              spot->timestamp, 0, spot->time_ms);
    }
  }

  brdVal.resource_id = board->board_info_->resource_id;
  brdVal.status = status;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = lastTimeRev / 1000;

  SpotValueManager::Instance().AddValue(brdVal, val_vector);
}

int64_t IEC61850reportpool::getMillisecondTimeNow() {
  std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>
      tp = std::chrono::time_point_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(
      tp.time_since_epoch());
  return tmp.count();
}

bool IEC61850reportpool::restart() {
  Info("board {} restart GI ", model->board->board_info_->resource_id);
  lastTime = 0;
  if (this->Pool.empty()) {
    IEC61850Board* iec61850board = static_cast<IEC61850Board*>(model->board);

    for (auto& reportItem : iec61850board->reportMap) {
      auto reportref = reportItem.first;
      // std::cout << reportref << std::endl;
      AddReportFromRef(reportref);
    }
  }
  bool flag = true;
  for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
    auto& report = iter->second;
    //已被使能的则跳过
    if (report->enableStatus) continue;
    IedClientError error;

    std::cout << "usable = "
              << (IedConnection_getState(this->model->GetConnection()) ==
                  IED_STATE_CONNECTED)
              << std::endl;
    std::cout << this->model->conn->GetRunningIP() << std::endl;

    error = report->StartRCB();
    if (error != IED_ERROR_OK) flag = false;
    report->Install(reportCallbackFunction, report.get());
  }
  run = flag;
  return flag;
}

bool IEC61850reportpool::collect() {
  if (this->getBoardStatus() == XbrotherStatus::StopCollect) {
    PushCommunicationError(XbrotherStatus::StopCollect);
    for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
      iter->second->enableStatus = false;
    }
    return false;
  }
  if (this->getBoardStatus() == XbrotherStatus::CommunicationError) {
    PushCommunicationError(XbrotherStatus::CommunicationError);
    for (auto iter = this->Pool.begin(); iter != this->Pool.end(); iter++) {
      iter->second->enableStatus = false;
    }
    return false;
  }

  if (!run) return false;

  int64_t timeNow = getMillisecondTimeNow();
  if (timeNow - lastTime < interval_ms) return false;
  lastTime = timeNow;

  std::unique_lock<std::mutex> lock(this->model->conn->mu_cv);
  if (this->model->conn == nullptr ||
      this->model->conn->getTerminalFlag() == false) {
    std::cout << "report GI collect exit" << std::endl;
    return false;
  }
  if (!this->model->conn->available()) return false;
  //    2. 总召
  this->GIALL();

  return true;
}

std::pair<std::string, iec61850::IBusiness*> IEC61850reportpool::build(
    IEC61850Board* board) {
  auto reportpool = new IEC61850reportpool(board->model.get());

  if (board->model->conn->available() == false) {
    reportpool->interval_ms = board->board_info_->limit_interval;
    return std::pair<std::string, iec61850::IBusiness*>("reportPool",
                                                        reportpool);
  }

  for (auto& report : reportpool->Pool) {
    std::cout << report.first << std::endl;
    std::cout << report.second->datasetRef << std::endl;
    report.second->Enable();
  }
  for (auto& reportItem : board->reportMap) {
    auto reportref = reportItem.first;
    // std::cout << reportref << std::endl;
    reportpool->AddReportFromRef(reportref);
    // auto& report = reportpool->Pool[reportref];
    // report->SetTrgOps(TRG_OPT_ALL);
    // report->SetOptFlds(2047);
    // report->SetEntryId("00000001");
  }

  // for (auto& report : reportpool->Pool) {
  //   report.second->Install(reportCallbackFunction, report.second.get());
  // }

  reportpool->interval_ms = board->board_info_->limit_interval;
  return std::pair<std::string, iec61850::IBusiness*>("reportPool", reportpool);
}
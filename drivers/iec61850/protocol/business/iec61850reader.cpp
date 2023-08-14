//
// Created by a on 2022/5/22.
//

#include "iec61850reader.h"

#include <config/collect_config.h>

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"
#include "spot_value_manager.h"

IEC61850reader::IEC61850reader(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  run = true;
}

IEC61850reader::~IEC61850reader() {}

bool IEC61850reader::readoperate() {
  auto temModel = model.lock();

  auto temBoard = temModel->board.lock();
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
  if (iec61850_board->readSpotMap.empty()) {
    Info("device have no read spot except report");
    return false;
  }
  std::vector<SpotValue> valList;
  std::string val_str = "";
  IedClientError err;
  MmsValue *read_result = nullptr;

  int64_t mTimestamp = this->getMillisecondTimeNow();
  int i = 0;
  for (auto spot : iec61850_board->readSpotValues) {
    auto par = iec61850_board->readSpotMap.find(spot->resource_id);
    if (par == iec61850_board->readSpotMap.end()) continue;
    val_str = "";
    if (par->second->fc != IEC61850_FC_NONE) {
      read_result = IedConnection_readObject(temModel->conn->GetRunningConn(),
                                             &err, par->second->ref.c_str(), par->second->fc);
    } else {
      std::cout << "FC is empty!" << std::endl;
      continue;
    }

    char buffer[500];
    uint32_t bufferSize = 500;
    if (read_result != nullptr) {
      switch (MmsValue_getType(read_result)) {
        case MMS_STRUCTURE:
        case MMS_BIT_STRING: {
          int size = MmsValue_getBitStringSize(read_result);
          if (size > (int)bufferSize) {
            memset(buffer, 0, bufferSize);
            break;
          }
          uint64_t bufint = 0;
          for (int ii = 0; ii < size; ii++) {
            bufint = bufint * 2;
            if (MmsValue_getBitStringBit(read_result, ii)) bufint += 1;
          }
          val_str = std::to_string(bufint);
        } break;

        case MMS_BOOLEAN:
          val_str = std::to_string(MmsValue_getBoolean(read_result));
          break;

        case MMS_FLOAT: {
          float floatValue = MmsValue_toFloat(read_result);
          floatValue = floatValue * par->second->rate;
          val_str = std::string(std::to_string(floatValue));
        } break;

        case MMS_INTEGER: {
          int64_t intValue = MmsValue_toInt64(read_result);
          intValue = intValue * par->second->rate;
          val_str = std::string(std::to_string(intValue));
        } break;

        case MMS_UNSIGNED: {
          uint uintValue = MmsValue_toUint32(read_result);
          uintValue = uintValue * par->second->rate;
          val_str = std::string(std::to_string(uintValue));
        } break;
        case MMS_VISIBLE_STRING:
          val_str = MmsValue_toString(read_result);
          break;
        case MMS_STRING:
          val_str = MmsValue_toString(read_result);
          break;
        case MMS_DATA_ACCESS_ERROR:
          val_str = std::string(std::to_string(MmsValue_toInt64(read_result)));
          break;
        default:
          break;
      }

      auto temSpot = SpotValue(par->second->standard_id, par->second->id, par->second->resource_id, val_str, XbrotherStatus::Normal, mTimestamp / 1000, 0, mTimestamp);
      temSpot.collect_ms = mTimestamp;
      valList.emplace_back(temSpot);

      iec61850_board->readSpotValues[i]->value = val_str;
      iec61850_board->readSpotValues[i]->status = XbrotherStatus::Normal;
      iec61850_board->readSpotValues[i]->timestamp = mTimestamp / 1000;
      iec61850_board->readSpotValues[i]->time_ms = mTimestamp;
      MmsValue_delete(read_result);
      read_result = nullptr;
    } else {
      valList.emplace_back(par->second->standard_id, par->second->id, par->second->resource_id,
                           iec61850_board->readSpotValues[i]->value, XbrotherStatus::CommunicationError, mTimestamp / 1000, XbrotherValueQuality::Invaild, mTimestamp);
    }
    i++;
  }
  SpotValue brdVal;
  brdVal.resource_id = temBoard->board_info_->resource_id;
  brdVal.status = XbrotherStatus::Normal;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = std::time(nullptr);
  SpotValueManager::Instance().AddValue(brdVal, valList);
  return true;
}

void IEC61850reader::PushCommunicationError(enum XbrotherStatus status) {
  SpotValue brdVal;
  auto temBoard = this->model.lock()->board.lock();
  if (temBoard == nullptr) {
    Error("board is null");
    return;
  }
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
  int64_t timeNow = IEC61850reader::getMillisecondTimeNow() / 1000;
  std::string collectRule;
  CollectConfig::Instance().ConfigGet("collect_rule", collectRule);

  std::vector<SpotValue> val_vector;
  XbrotherValueQuality valueQuality = XbrotherValueQuality::Invaild;
  for (auto &spot : iec61850_board->readSpotValues) {
    std::string result = "0";
    //第一次采集就失败
    if (spot->time_ms == 0) {
      spot->value = "0";
      if (collectRule == "new") {
        result = spot->value;
      }
    } else {
      if (collectRule == "new") {
        result = spot->value;
        valueQuality = XbrotherValueQuality::OldData;
      }
      if (status == XbrotherStatus::StopCollect)
        timeNow = spot->collect_ms;
    }
    SpotValue temSpot(spot->standard_id, spot->id, spot->resource_id, result, status, spot->timestamp, valueQuality, spot->time_ms);
    temSpot.collect_ms = timeNow;
    val_vector.emplace_back(temSpot);
  }

  brdVal.resource_id = temBoard->board_info_->resource_id;
  brdVal.status = status;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = timeNow;

  SpotValueManager::Instance().AddValue(brdVal, val_vector);
}

int64_t IEC61850reader::getMillisecondTimeNow() {
  std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>
      tp = std::chrono::time_point_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(
      tp.time_since_epoch());
  return tmp.count();
}

bool IEC61850reader::collect() {
  std::this_thread::sleep_for(std::chrono::milliseconds(20));

  if (this->getBoardStatus() == XbrotherStatus::StopCollect) {
    PushCommunicationError(XbrotherStatus::StopCollect);
    return false;
  }
  if (this->getBoardStatus() == XbrotherStatus::CommunicationError) {
    PushCommunicationError(XbrotherStatus::CommunicationError);
    return false;
  }

  if (!run) return false;

  int64_t timeNow = getMillisecondTimeNow();
  if (timeNow - lastTime < interval_ms) return false;
  lastTime = timeNow;

  auto temModel = this->model.lock();
  if (temModel->conn == nullptr || temModel->conn->getTerminalFlag() == false) {
    std::cout << "read collect exit" << std::endl;
    return false;
  }

  if (!temModel->conn->available()) return false;

  this->readoperate();
  return true;
}

bool IEC61850reader::start() {
  return true;
}

bool IEC61850reader::exit() {
  run = false;
  return true;
}

bool IEC61850reader::restart() {
  lastTime = 0;
  run = true;
  return true;
}

std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> IEC61850reader::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  std::shared_ptr<IEC61850reader> reader =
      std::make_shared<IEC61850reader>(iec61850Board->model);
  reader->interval_ms = iec61850Board->board_info_->limit_interval;
  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>("reader",
                                                                      reader);
}

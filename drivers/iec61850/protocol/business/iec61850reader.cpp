//
// Created by a on 2022/5/22.
//

#include "iec61850reader.h"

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
  for (auto par : iec61850_board->readSpotMap) {
    val_str = "";
    if (!par.second->fc_str.empty() && par.second->fc_str == "FC_MX") {
      read_result =
          IedConnection_readObject(temModel->conn->GetRunningConn(), &err,
                                   par.second->ref.c_str(), IEC61850_FC_MX);
    } else if (!par.second->fc_str.empty() && par.second->fc_str == "FC_DC") {
      read_result =
          IedConnection_readObject(temModel->conn->GetRunningConn(), &err,
                                   par.second->ref.c_str(), IEC61850_FC_DC);
    } else if (par.second->fc_str.empty()) {
      std::cout << "FC is empty!" << std::endl;
      continue;
    }
    if (err != IED_ERROR_OK) {
      std::cout << "read DA failed!" << std::endl;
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
          val_str =
              std::string(std::to_string(MmsValue_getBoolean(read_result)));
          break;

        case MMS_FLOAT:
          val_str = std::string(std::to_string(MmsValue_toFloat(read_result)));
          break;

        case MMS_INTEGER:
          val_str = std::string(std::to_string(MmsValue_toInt64(read_result)));
          break;

        case MMS_UNSIGNED:
          val_str = std::string(std::to_string(MmsValue_toUint32(read_result)));
          break;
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

      valList.emplace_back(par.second->standard_id, par.second->id, par.second->resource_id,
                           val_str, XbrotherStatus::Normal, mTimestamp / 1000, 0, mTimestamp);

      iec61850_board->readSpotValues[i]->value = val_str;
      iec61850_board->readSpotValues[i]->status = XbrotherStatus::Normal;
      iec61850_board->readSpotValues[i]->timestamp = mTimestamp / 1000;
      iec61850_board->readSpotValues[i]->time_ms = mTimestamp;
    } else {
      // Error("board {} read {}  {} failed", temBoard->board_info_->resource_id,
      //       par.second->resource_id, par.second->ref);
      //没读到推送之前的数据，状态为通信错误
      valList.emplace_back(par.second->standard_id, par.second->id, par.second->resource_id,
                           iec61850_board->readSpotValues[i]->value, XbrotherStatus::CommunicationError, mTimestamp / 1000, 0, mTimestamp);
    }
    i++;
  }
  SpotValue brdVal;
  brdVal.resource_id = temBoard->board_info_->resource_id;
  brdVal.status = temBoard->status_.Value();
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = mTimestamp / 1000;
  SpotValueManager::Instance().AddValue(brdVal, valList);
  return true;
}

void IEC61850reader::PushCommunicationError(enum XbrotherStatus status) {
  SpotValue brdVal;
  auto board = this->model.lock()->board.lock();
  if (board == nullptr) {
    Error("board is null");
    return;
  }
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(board);

  std::vector<SpotValue> val_vector;
  for (auto &spot : iec61850_board->readSpotValues) {
    val_vector.emplace_back(spot->standard_id, spot->id, spot->resource_id, spot->value, status,
                            spot->timestamp, 0, spot->time_ms);
  }

  brdVal.resource_id = board->board_info_->resource_id;
  brdVal.status = status;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = lastTime / 1000;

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

bool IEC61850reader::start() { return true; }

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

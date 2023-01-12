//
// Created by a on 2022/5/22.
//

#include "iec61850reader.h"

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"
#include "spot_value_manager.h"

IEC61850reader::IEC61850reader(IEC61850model *model) {
  this->model = model;
  run = true;
  // auto now = std::chrono::system_clock::now();
  // lastTime = std::chrono::system_clock::to_time_t(now);
}

IEC61850reader::~IEC61850reader() {}

bool IEC61850reader::readoperate() {
  auto board = model->board;
  auto iec61850_board = static_cast<IEC61850Board *>(board);
  if (iec61850_board->readSpotMap.empty()) {
    Info("device have no read spot except report");
    return false;
  }
  std::vector<SpotValue> valList;
  std::string val_str = "";
  IedClientError err;
  MmsValue *read_result = NULL;

  int64_t mTimestamp = this->getMillisecondTimeNow();
  int i = 0;
  for (auto par : iec61850_board->readSpotMap) {
    val_str = "";
    if (!par.second->fc_str.empty() && par.second->fc_str == "FC_MX") {
      read_result =
          IedConnection_readObject(model->conn->GetRunningConn(), &err,
                                   par.second->ref.c_str(), IEC61850_FC_MX);
    } else if (!par.second->fc_str.empty() && par.second->fc_str == "FC_DC") {
      read_result =
          IedConnection_readObject(model->conn->GetRunningConn(), &err,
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
    if (read_result != NULL) {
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

      // std::cout << "read DA:  " << par.second->ref << "  value: " << val_str
      //           << "  type: " << MmsValue_getTypeString(read_result)
      //           << std::endl;
      valList.emplace_back(par.second->id, par.second->resource_id, val_str,
                           XbrotherStatus::Normal, mTimestamp / 1000, 0,
                           mTimestamp);

      iec61850_board->readSpotValues[i]->value = val_str;
      iec61850_board->readSpotValues[i]->status = XbrotherStatus::Normal;
      iec61850_board->readSpotValues[i]->timestamp = mTimestamp / 1000;
      iec61850_board->readSpotValues[i]->time_ms = mTimestamp;
    } else {
      Error("board {} read {}  {} failed",
            model->board->board_info_->resource_id, par.second->resource_id,
            par.second->ref);
    }
    i++;
  }
  SpotValue brdVal;
  brdVal.resource_id = board->board_info_->resource_id;
  brdVal.status = iec61850_board->iec61850status_;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = mTimestamp / 1000;
  SpotValueManager::Instance().AddValue(brdVal, valList);
  return true;
}

void IEC61850reader::PushCommunicationError(enum XbrotherStatus status) {
  SpotValue brdVal;
  auto board = this->model->board;
  auto iec61850_board = static_cast<IEC61850Board *>(board);

  std::vector<SpotValue> val_vector;
  for (auto &spot : iec61850_board->readSpotValues) {
    val_vector.emplace_back(spot->id, spot->resource_id, spot->value, status,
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

  std::unique_lock<std::mutex> lock(this->model->conn->mu_cv);
  if (this->model->conn == nullptr ||
      this->model->conn->getTerminalFlag() == false) {
    std::cout << "read collect exit" << std::endl;
    return false;
  }

  if (!this->model->conn->available()) return false;

  this->readoperate();
  return true;
}

bool IEC61850reader::start() {
  Info("board {} read start", model->board->board_info_->resource_id);
  return true;
}

bool IEC61850reader::exit() {
  run = false;
  std::cout << "read exit" << std::endl;
  return true;
}

bool IEC61850reader::restart() {
  lastTime = 0;
  run = true;
  Info("board {} restart read ", model->board->board_info_->resource_id);
  return true;
}

std::pair<std::string, iec61850::IBusiness *> IEC61850reader::build(
    IEC61850Board *board) {
  auto reader = new IEC61850reader(board->model.get());
  reader->interval_ms = board->board_info_->limit_interval;
  return std::pair<std::string, iec61850::IBusiness *>("reader", reader);
}

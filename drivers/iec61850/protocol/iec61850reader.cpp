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
  // std::cout << "读开始" << std::endl;
  auto board = model->board;
  auto iec61850_board = static_cast<IEC61850Board *>(board);
  if (iec61850_board->resouceidSpotMap.empty()) {
    Info("device have no read spot except report");
    std::cout << "device have no read spot except report" << std::endl;
    return false;
  }
  std::vector<SpotValue> valList;
  std::string val_str = "";
  IedClientError err;
  MmsValue *read_result;

  time_t now = time(NULL);
  tm *tm_t = localtime(&now);
  for (auto par : iec61850_board->resouceidSpotMap) {
    val_str = "";
    // std::cout << "fc :" << par.second->fc_str << std::endl;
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
    switch (MmsValue_getType(read_result)) {
      case MMS_STRUCTURE:
      case MMS_BIT_STRING: {
        int size = MmsValue_getBitStringSize(read_result);
        if (size > bufferSize) {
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
        val_str = std::string(std::to_string(MmsValue_getBoolean(read_result)));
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
    }
    std::cout << "read DA:  " << par.second->ref << "  value: " << val_str
              << "  type: " << MmsValue_getTypeString(read_result) << std::endl;
    valList.emplace_back(par.second->id, par.second->resource_id, val_str,
                         XbrotherStatus::Normal, tm_t->tm_sec, 0,
                         tm_t->tm_sec * 1000);
  }
  SpotValue brdVal;
  brdVal.resource_id = board->board_info_->resource_id;
  brdVal.status = iec61850_board->iec61850status_;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = tm_t->tm_sec;
  SpotValueManager::Instance().AddValue(brdVal, valList);
  // std::cout << "读结束" << std::endl;
  return true;
}

void IEC61850reader::PushCommunicationError(int errType) {
  SpotValue brdVal;
  auto board = this->model->board;
  auto iec61850_board = static_cast<IEC61850Board *>(board);

  time_t now = time(NULL);
  tm *tm_t = localtime(&now);
  XbrotherStatus iec61850boardState = XbrotherStatus::StopCollect;
  if (errType == 2) iec61850boardState = XbrotherStatus::CommunicationError;

  std::vector<SpotValue> val_vector;
  for (auto &par : iec61850_board->resouceidSpotMap) {
    val_vector.emplace_back(par.second->id, par.second->resource_id, "-",
                            iec61850boardState, tm_t->tm_sec, 0,
                            tm_t->tm_sec * 1000);
  }

  brdVal.resource_id = board->board_info_->resource_id;
  brdVal.status = iec61850boardState;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = tm_t->tm_sec;
  SpotValueManager::Instance().AddValue(brdVal, val_vector);
}

bool IEC61850reader::collect() {
  {
    // 1. 等待internal，如果模型死亡，会立即退出
    if (!run) return false;
    // std::this_thread::sleep_for(std::chrono::milliseconds(this->interval_ms));

    auto now = std::chrono::system_clock::now();
    time_t timeNow = std::chrono::system_clock::to_time_t(now);
    if (timeNow - lastTime < (interval_ms / 1000)) return false;
    lastTime = timeNow;

    std::cout << "read  collect start" << std::endl;
    std::unique_lock<std::mutex> lock(this->model->conn->mu_cv);
    // this->model->conn->cv.wait_for(
    //     lock, std::chrono::milliseconds(this->interval_ms));

    if (this->model->conn == nullptr ||
        this->model->conn->getTerminalFlag() == false) {
      std::cout << "read collect exit" << std::endl;
      return false;
    }
  }
  if (this->getBoardStatus() == XbrotherStatus::StopCollect) {
    PushCommunicationError(1);
    return false;
  }
  if (this->getBoardStatus() == XbrotherStatus::CommunicationError) {
    PushCommunicationError(2);
    return false;
  }
  if (!this->model->conn->available()) return false;
  // 2.读取
  std::cout << "read collect start.." << std::endl;
  this->readoperate();
  std::cout << "read collect over.." << std::endl;
  return true;
}

bool IEC61850reader::start() {
  // std::cout << "read start.." << std::endl;
  //  业务逻辑
  //  readCollector = std::thread(&IEC61850reader::collect, this);
  return true;
}

bool IEC61850reader::exit() {
  // if (readCollector.joinable()) readCollector.join();
  run = false;
  std::cout << "read exit" << std::endl;
  return true;
}

bool IEC61850reader::restart() {
  run = true;
  return true;
}

std::pair<std::string, iec61850::IBusiness *> IEC61850reader::build(
    IEC61850Board *board) {
  auto reader = new IEC61850reader(board->model.get());
  reader->interval_ms = board->board_info_->limit_interval;
  return std::pair<std::string, iec61850::IBusiness *>("reader", reader);
}

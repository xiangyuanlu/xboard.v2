//
// Created by a on 2022/5/22.
//

#include "iec61850writecontrollor.h"

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"

IEC61850WriteController::IEC61850WriteController(
    std::shared_ptr<IEC61850Model> model) {
  this->model = model;
}

IEC61850WriteController::~IEC61850WriteController() {}

bool IEC61850WriteController::writeOperate(std::string &ref, float inVal) {
  auto temModel = model.lock();
  if (temModel != nullptr && temModel->conn->available()) {
    IedClientError err;
    // 设置值
    MmsValue *setVal = MmsValue_newFloat(inVal);
    IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, ref.c_str(),
                              IEC61850_FC_SP, setVal);
    MmsValue_delete(setVal);
    if (err != IED_ERROR_OK) {
      Info("set ref {} value {} failed", ref, inVal);
      return false;
    }
    Info("set ref {} value {} successed", ref, inVal);
    return true;
  } else {
    return false;
  }
}

bool IEC61850WriteController::writeOperate(std::string &ref, sMmsValue *inVal) {
  auto temModel = model.lock();
  //判断连接是否可用
  if (temModel == nullptr && temModel->conn->available() == false) {
    return false;
  }

  IedClientError err;
  MmsValue *setVal;
  //写入遥调值
  setVal = inVal;

  auto temBoard = temModel->board.lock();
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);

  if (iec61850_board->refWriteSpotMap[ref]->fc_str == "FC_DC") {
    IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, ref.c_str(),
                              IEC61850_FC_DC, setVal);
  } else if (iec61850_board->refWriteSpotMap[ref]->fc_str == "FC_SP") {
    IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, ref.c_str(),
                              IEC61850_FC_SP, setVal);
  }

  // // 判断类型
  // if (MmsValue_getType(inVal) == MMS_FLOAT) {
  //   setVal = inVal;
  //   IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                             ref.c_str(), IEC61850_FC_SP, setVal);
  // } else if (MmsValue_getType(inVal) == MMS_INTEGER) {
  //   setVal = inVal;
  //   IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                             ref.c_str(), IEC61850_FC_SP, setVal);
  //   std::cout << "set ref:  " << ref << "  value: " <<
  //   MmsValue_toInt64(inVal)
  //             << std::endl;
  // } else if (MmsValue_getType(inVal) == MMS_STRING) {
  //   auto board = model->board;
  //   auto iec61850_board = static_cast<IEC61850Board *>(board);
  //   setVal = inVal;
  //   if (iec61850_board->refWriteSpotMap[ref]->fc_str == "FC_DC") {
  //     IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                               ref.c_str(), IEC61850_FC_DC, setVal);
  //   } else if (iec61850_board->refWriteSpotMap[ref]->fc_str == "FC_SP") {
  //     IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                               ref.c_str(), IEC61850_FC_SP, setVal);
  //   }
  //   std::cout << "set ref:  " << ref
  //             << "  value: " << MmsValue_toString(inVal)
  //             << " FC: " << iec61850_board->refWriteSpotMap[ref]->fc_str
  //             << std::endl;
  // } else if (MmsValue_getType(inVal) == MMS_VISIBLE_STRING) {
  //   auto board = model->board;
  //   auto iec61850_board = static_cast<IEC61850Board *>(board);
  //   setVal = inVal;
  //   if (iec61850_board->refWriteSpotMap[ref]->fc_str == "FC_DC") {
  //     IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                               ref.c_str(), IEC61850_FC_DC, setVal);
  //   } else if (iec61850_board->refWriteSpotMap[ref]->fc_str == "FC_SP") {
  //     IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                               ref.c_str(), IEC61850_FC_SP, setVal);
  //   }
  //   std::cout << "set ref:  " << ref
  //             << "  value: " << MmsValue_toString(inVal)
  //             << " FC: " << iec61850_board->refWriteSpotMap[ref]->fc_str
  //             << std::endl;
  // }
  char valbuf[100];
  MmsValue_printToBuffer(inVal, valbuf, 100);
  if (err != IED_ERROR_OK) {
    Info("set ref {}  =  {} failed", ref, std::string(valbuf));
    return false;
  }
  Info("set ref {}  =  {} successed", ref, std::string(valbuf));
  return true;
}

bool IEC61850WriteController::start() { return true; }

bool IEC61850WriteController::exit() { return true; }

std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> IEC61850WriteController::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  auto writecontroller =
      std::make_shared<IEC61850WriteController>(iec61850Board->model);
  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>(
      "writecontroller", writecontroller);
}

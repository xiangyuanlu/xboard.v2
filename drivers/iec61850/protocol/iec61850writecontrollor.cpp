//
// Created by a on 2022/5/22.
//

#include "iec61850writecontrollor.h"

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"

iec61850writecontroller::iec61850writecontroller(iec61850model *model) {
  this->model = model;
}

iec61850writecontroller::~iec61850writecontroller() {}

bool iec61850writecontroller::writeoperate(std::string &ref, float inVal) {
  IedClientError err;
  // 设置值
  MmsValue *setVal = MmsValue_newFloat(inVal);
  IedConnection_writeObject(model->conn->GetRunningConn(), &err, ref.c_str(),
                            IEC61850_FC_SP, setVal);
  MmsValue_delete(setVal);
  if (err != IED_ERROR_OK) {
    Info("set ref {} value {} failed", ref, inVal);
    std::cout << "set ref  " << ref << "value  " << inVal << "failed!"
              << std::endl;
    return false;
  }
  std::cout << "set ref  " << ref << "value  " << inVal << "successed!"
            << std::endl;
  return true;
}

bool iec61850writecontroller::writeoperate(std::string &ref, sMmsValue *inVal) {
  //判断连接是否可用
  if (model->conn->available() == false) {
    return false;
  }

  IedClientError err;
  MmsValue *setVal;
  //写入遥调值
  setVal = inVal;

  auto board = model->board;
  auto iec61850_board = static_cast<IEC61850Board *>(board);

  if (iec61850_board->ref_writespot_map[ref]->fc_str == "FC_DC") {
    IedConnection_writeObject(model->conn->GetRunningConn(), &err, ref.c_str(),
                              IEC61850_FC_DC, setVal);
  } else if (iec61850_board->ref_writespot_map[ref]->fc_str == "FC_SP") {
    IedConnection_writeObject(model->conn->GetRunningConn(), &err, ref.c_str(),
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
  //   if (iec61850_board->ref_writespot_map[ref]->fc_str == "FC_DC") {
  //     IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                               ref.c_str(), IEC61850_FC_DC, setVal);
  //   } else if (iec61850_board->ref_writespot_map[ref]->fc_str == "FC_SP") {
  //     IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                               ref.c_str(), IEC61850_FC_SP, setVal);
  //   }
  //   std::cout << "set ref:  " << ref
  //             << "  value: " << MmsValue_toString(inVal)
  //             << " FC: " << iec61850_board->ref_writespot_map[ref]->fc_str
  //             << std::endl;
  // } else if (MmsValue_getType(inVal) == MMS_VISIBLE_STRING) {
  //   auto board = model->board;
  //   auto iec61850_board = static_cast<IEC61850Board *>(board);
  //   setVal = inVal;
  //   if (iec61850_board->ref_writespot_map[ref]->fc_str == "FC_DC") {
  //     IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                               ref.c_str(), IEC61850_FC_DC, setVal);
  //   } else if (iec61850_board->ref_writespot_map[ref]->fc_str == "FC_SP") {
  //     IedConnection_writeObject(model->conn->GetRunningConn(), &err,
  //                               ref.c_str(), IEC61850_FC_SP, setVal);
  //   }
  //   std::cout << "set ref:  " << ref
  //             << "  value: " << MmsValue_toString(inVal)
  //             << " FC: " << iec61850_board->ref_writespot_map[ref]->fc_str
  //             << std::endl;
  // }
  char valbuf[100];
  MmsValue_printToBuffer(inVal, valbuf, 100);
  if (err != IED_ERROR_OK) {
    Info("set ref {}  =  {} failed", ref, std::string(valbuf));
    std::cout << "set ref  " << ref << " failed!" << std::endl;
    std::cout << "err:  " << err << std::endl;
    return false;
  }
  Info("set ref {}  =  {} successed", ref, std::string(valbuf));
  std::cout << "set ref  " << ref << " successed!" << std::endl;
  return true;
}

bool iec61850writecontroller::start() { return true; }

bool iec61850writecontroller::exit() { return true; }

std::pair<std::string, iec61850::IBusiness *> iec61850writecontroller::build(
    IEC61850Board *board) {
  auto writecontroller = new iec61850writecontroller(board->model.get());
  return std::pair<std::string, iec61850::IBusiness *>("writecontroller",
                                                       writecontroller);
}

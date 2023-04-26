#include "settingGroupManager.h"

#include "../../iec61850_agent.h"
#include "../../iec61850_board.h"
#include "../iec61850model.h"
#include "spot_value_manager.h"
using defer = std::shared_ptr<void>;
int SGSpot::spotNum = 0;
SettingGroupManager::SettingGroupManager(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  run = false;
  hasSettingDataSet = false;
  mSGCB = std::make_shared<SettingGroup>();
}

SettingGroupManager::~SettingGroupManager() {}

bool SettingGroupManager::readoperate() { return true; }

IedClientError SettingGroupManager::getSGCBFromMmsValue(MmsValue* origin) {
  if (origin == nullptr) {
    return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  }

  if (MmsValue_getType(origin) == MMS_DATA_ACCESS_ERROR) {
    Debug("DEBUG_IED_CLIENT: getRCBValues returned data-access-error");
    return IED_ERROR_OBJECT_ACCESS_UNSUPPORTED;
  }

  if (MmsValue_getType(origin) != MMS_STRUCTURE) {
    Debug("DEBUG_IED_CLIENT: getRCBValues returned wrong type!\n");
    return IED_ERROR_UNKNOWN;
  }
  if (!checkMmsType(origin, 0, MMS_UNSIGNED)) return IED_ERROR_TYPE_INCONSISTENT;
  if (!checkMmsType(origin, 1, MMS_UNSIGNED)) return IED_ERROR_TYPE_INCONSISTENT;
  if (!checkMmsType(origin, 2, MMS_UNSIGNED)) return IED_ERROR_TYPE_INCONSISTENT;
  if (!checkMmsType(origin, 3, MMS_BOOLEAN)) return IED_ERROR_TYPE_INCONSISTENT;
  if (!checkMmsType(origin, 4, MMS_UTC_TIME)) return IED_ERROR_TYPE_INCONSISTENT;

  mSGCB->numOfSGs = MmsValue_toUint32(MmsValue_getElement(origin, 0));
  mSGCB->actSG = MmsValue_toUint32(MmsValue_getElement(origin, 1));
  mSGCB->editSG = MmsValue_toUint32(MmsValue_getElement(origin, 2));
  mSGCB->cnfEdit = MmsValue_getBoolean(MmsValue_getElement(origin, 3));
  mSGCB->timestamp = MmsValue_getUtcTimeInMs(MmsValue_getElement(origin, 4));
  return IED_ERROR_OK;
}

bool SettingGroupManager::checkMmsType(MmsValue* value, int index, MmsType type) {
  MmsValue* element = MmsValue_getElement(value, index);

  if (element == nullptr) return false;

  if (MmsValue_getType(element) == type)
    return true;
  else
    return false;
}

void SettingGroupManager::parseLogicalDevice(const std::string& refOfLD) {
  auto temModel = model.lock();
  IedClientError err;
  LinkedList logicalNodes = IedConnection_getLogicalDeviceDirectory(
      temModel->conn->GetRunningConn(), &err, refOfLD.c_str());
  defer _{nullptr, [&](...) {
            if (logicalNodes != nullptr) {
              LinkedList_destroy(logicalNodes);
              logicalNodes = nullptr;
            }
          }};
  if (logicalNodes != nullptr) {
    LinkedList logicalNode = LinkedList_getNext(logicalNodes);
    while (logicalNode != nullptr) {
      std::string lnName = refOfLD + "/" + (char*)logicalNode->data;
      parseLogicalNode(lnName);
      logicalNode = LinkedList_getNext(logicalNode);
    }
  }
}

void SettingGroupManager::parseLogicalNode(const std::string& ln) {
  auto temModel = model.lock();
  IedClientError err;

  // readSetingDataSetFromLN(ln);
  // if (hasSettingDataSet) return;
  //没找到定值数据集则遍历LN
  LinkedList dataObjects = IedConnection_getLogicalNodeDirectory(
      temModel->conn->GetRunningConn(), &err, ln.c_str(), ACSI_CLASS_DATA_OBJECT);
  if (dataObjects != nullptr) {
    LinkedList dataObject = LinkedList_getNext(dataObjects);
    while (dataObject != nullptr) {
      std::string doName = (char*)dataObject->data;
      doName = ln + "." + doName;
      dataObject = LinkedList_getNext(dataObject);
      getDataByFC(doName, IEC61850_FC_SG, 0);
    }
  }
  if (dataObjects != nullptr) {
    LinkedList_destroy(dataObjects);
    dataObjects = nullptr;
  }
}

//递归解析DO中功能约束为SG的DA，一直解到最下层取出地址
void SettingGroupManager::getDataByFC(const std::string& doRef, FunctionalConstraint FC, int deep) {
  IedClientError error;
  auto temModel = model.lock();
  auto temboard = temModel->board.lock();
  if (temboard == nullptr) return;
  LinkedList dataAttributes = IedConnection_getDataDirectoryByFC(temModel->conn->GetRunningConn(),
                                                                 &error, doRef.c_str(), FC);
  //本层是最后一层时再调用函数返回是空的则构建定值数据，深度不为0防止解析不含SG的DO
  if (dataAttributes != nullptr) {
    LinkedList dataAttribute = LinkedList_getNext(dataAttributes);
    if (dataAttribute == nullptr && deep != 0) {
      std::shared_ptr<SGSpot> sgSpot = std::make_shared<SGSpot>();
      sgSpot->id = temboard->board_info_->resource_id + "_" + std::to_string(SGSpot::spotNum);
      sgSpot->reference = doRef;
      SGValues.emplace_back(sgSpot);
      std::cout << "doref: " << doRef << " " << sgSpot->id << std::endl;
    }
    while (dataAttribute != nullptr) {
      std::string daName = (char*)dataAttribute->data;
      daName = doRef + "." + daName;
      dataAttribute = LinkedList_getNext(dataAttribute);
      getDataByFC(daName, FC, deep + 1);
    }
  }
  if (dataAttributes != nullptr) {
    LinkedList_destroy(dataAttributes);
    dataAttributes = nullptr;
  }
}

IedClientError SettingGroupManager::readSetingDataSetFromLN(const std::string& LNRef) {
  IedClientError error;
  auto temModel = model.lock();
  LinkedList dataSets = IedConnection_getLogicalNodeDirectory(
      temModel->conn->GetRunningConn(), &error, LNRef.c_str(), ACSI_CLASS_DATA_SET);
  defer _{nullptr, [&](...) {
            if (dataSets != nullptr) {
              LinkedList_destroy(dataSets);
              dataSets = nullptr;
            }
          }};
  if (error != IED_ERROR_OK) {
    return error;
  }
  error = IedClientError::IED_ERROR_OBJECT_DOES_NOT_EXIST;
  if (dataSets != nullptr) {
    LinkedList dataSet = LinkedList_getNext(dataSets);
    while (dataSet != nullptr) {
      std::string dataSetRef = LNRef + "." + (char*)dataSet->data;
      if (ParseDataSet(dataSetRef) == IED_ERROR_OK) {
        error = IED_ERROR_OK;
      }
      dataSet = LinkedList_getNext(dataSet);
    }
  }
  return error;
}
IedClientError SettingGroupManager::ParseDataSet(const std::string& dataSetRef) {
  IedClientError error;
  auto temModel = model.lock();
  auto temBoard = temModel->board.lock();
  bool isDelete;
  LinkedList dataSetMembers = IedConnection_getDataSetDirectory(
      temModel->conn->GetRunningConn(), &error, dataSetRef.c_str(), &isDelete);
  defer _{nullptr, [&](...) {
            if (dataSetMembers != nullptr) {
              LinkedList_destroy(dataSetMembers);
              dataSetMembers = nullptr;
            }
          }};
  if (error != IED_ERROR_OK) return error;
  LinkedList dataSetMember = LinkedList_getNext(dataSetMembers);
  while (dataSetMember != nullptr) {
    std::string dataSetMemberRef = (char*)dataSetMember->data;
    size_t pos = dataSetMemberRef.find("[SG]");
    if (pos == std::string::npos) {
      return IED_ERROR_OBJECT_INVALIDATED;
    } else {
      dataSetMemberRef = dataSetMemberRef.erase(pos, 4);
      std::shared_ptr<SGSpot> sgSpot = std::make_shared<SGSpot>();
      sgSpot->id = temBoard->board_info_->resource_id + "_" + std::to_string(SGSpot::spotNum);
      sgSpot->reference = dataSetMemberRef;
      SGValues.emplace_back(sgSpot);
      std::cout << "dataSetMemberRef: " << dataSetMemberRef << " " << sgSpot->id << std::endl;
    }
    dataSetMember = LinkedList_getNext(dataSetMember);
  }
  hasSettingDataSet = true;
  return IED_ERROR_OK;
}

IedClientError SettingGroupManager::selectActiveSG(const std::string& SGCBRef, int num) {
  auto temModel = model.lock();
  IedClientError err;
  std::string reference = SGCBRef + ".ActSG";
  MmsValue* actSGValue = MmsValue_newUnsignedFromUint32(num);
  IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, reference.c_str(),
                            IEC61850_FC_SP, actSGValue);
  delete actSGValue;
  return err;
}

IedClientError SettingGroupManager::selectEditSG(const std::string& SGCBRef, int num) {
  auto temModel = model.lock();
  IedClientError err;
  MmsValue* editSGValue = MmsValue_newUnsignedFromUint32(num);
  std::string reference = SGCBRef + ".EditSG";
  IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, reference.c_str(),
                            IEC61850_FC_SP, editSGValue);
  delete editSGValue;
  return err;
}

IedClientError SettingGroupManager::setEditSGValues(const std::string& ref, MmsValue* value) {
  auto temModel = model.lock();
  IedClientError err;
  if (value == nullptr) {
    return IED_ERROR_UNKNOWN;
  }
  IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, ref.c_str(), IEC61850_FC_SE,
                            value);
  return err;
}

IedClientError SettingGroupManager::confirmEditSGValues(const std::string& SGCBRef) {
  auto temModel = model.lock();
  MmsValue* confirmValue = MmsValue_newBoolean(true);
  std::string reference = SGCBRef + ".CnfEdit";
  IedClientError error;
  IedConnection_writeObject(temModel->conn->GetRunningConn(), &error, reference.c_str(),
                            IEC61850_FC_SP, confirmValue);
  MmsValue_delete(confirmValue);
  return error;
}

IedClientError SettingGroupManager::getSGValues(FunctionalConstraint fc) {
  //读之前必须先选择编辑区
  IedClientError error;
  auto temModel = model.lock();
  MmsValue* readResult = nullptr;
  defer _{nullptr, [&](...) {
            if (readResult != nullptr) {
              MmsValue_delete(readResult);
              readResult = nullptr;
            }
          }};
  for (auto spot : SGValues) {
    readResult = IedConnection_readObject(temModel->conn->GetRunningConn(), &error,
                                          spot->reference.c_str(), fc);
    if (readResult == nullptr) continue;
    std::string val;
    switch (MmsValue_getType(readResult)) {
      case MmsType::MMS_FLOAT: {
        spot->type = MmsType::MMS_FLOAT;
        val = std::to_string(MmsValue_toFloat(readResult));
        break;
      }
      case MmsType::MMS_INTEGER: {
        spot->type = MmsType::MMS_INTEGER;
        val = std::to_string(MmsValue_toInt64(readResult));
        break;
      }
      case MmsType::MMS_BOOLEAN: {
        spot->type = MmsType::MMS_BOOLEAN;
        val = std::to_string(MmsValue_getBoolean(readResult));
        break;
      }
      case MmsType::MMS_STRING: {
        spot->type = MmsType::MMS_STRING;
        val = MmsValue_toString(readResult);
        break;
      }
      case MmsType::MMS_UTC_TIME: {
        spot->type = MmsType::MMS_UTC_TIME;
        val = std::to_string(MmsValue_getUtcTimeInMs(readResult));
        break;
      }
      default:
        Info("board {},undefined settingValue Type: {}",
             temModel->board.lock()->board_info_->resource_id, MmsValue_getType(readResult));
        break;
    }
    if (fc == IEC61850_FC_SG)
      spot->activeValue = val;
    else
      spot->editValue = val;
    if (readResult != nullptr) {
      MmsValue_delete(readResult);
      readResult = nullptr;
    }
  }
  return IedClientError::IED_ERROR_OK;
}

IedClientError SettingGroupManager::getSGCBValues(const std::string& SGCBRef,
                                                  FunctionalConstraint fc) {
  auto temModel = model.lock();
  IedClientError error;
  MmsValue* readResult = nullptr;
  defer _{nullptr, [&](...) {
            if (readResult != nullptr) {
              MmsValue_delete(readResult);
              readResult = nullptr;
            }
          }};
  readResult =
      IedConnection_readObject(temModel->conn->GetRunningConn(), &error, SGCBRef.c_str(), fc);
  if (error != IED_ERROR_OK) {
    Error("board {} get SGCB failed, IedClientError:{}",
          temModel->board.lock()->board_info_->resource_id, error);
    return error;
  }
  error = getSGCBFromMmsValue(readResult);
  return error;
}

bool SettingGroupManager::collect() {
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  auto temModel = this->model.lock();
  if (temModel->conn == nullptr || temModel->conn->getTerminalFlag() == false) {
    std::cout << "read collect exit" << std::endl;
    return false;
  }

  this->readoperate();
  return true;
}

bool SettingGroupManager::start() {
  if (getSGCBFromModel()) {
    parseLogicalDevice(deviceName);
    //读定值控制块
    getSGCBValues(SGCBRef, IEC61850_FC_SP);
    sleep(1);
    //读激活区定值
    getSGValues(IEC61850_FC_SG);
    sleep(1);
    //选择编辑区定值组
    selectEditSG(SGCBRef, 2);
    //设置定值
    if (!SGValues.empty()) {
      auto temSpot = SGValues.back();
      MmsValue* res = MmsValue_newBoolean(true);
      setEditSGValues(temSpot->reference, res);
      MmsValue_delete(res);
    }
    confirmEditSGValues(SGCBRef);
    selectEditSG(SGCBRef, 2);
    sleep(300);
    //读编辑区定值组
    getSGValues(IEC61850_FC_SE);
    //设置激活区定值组
    selectActiveSG(SGCBRef, 2);
    //读激活区定值组
    getSGValues(IEC61850_FC_SG);
    run = true;
    return true;
  }
  return false;
}

bool SettingGroupManager::exit() {
  run = false;
  return true;
}

bool SettingGroupManager::restart() {
  run = true;
  return true;
}

bool SettingGroupManager::getSGCBFromModel() {
  auto temModel = model.lock();
  IedClientError err;
  MmsValue* read_result = nullptr;
  LinkedList LDs = IedConnection_getLogicalDeviceList(temModel->conn->GetRunningConn(), &err);
  std::shared_ptr<void> _(nullptr, [&](...) {
    if (read_result != nullptr) {
      MmsValue_delete(read_result);
      read_result = nullptr;
    }
    if (LDs != nullptr) {
      LinkedList_destroy(LDs);
      LDs = nullptr;
    }
  });

  std::string temSGCBref;
  if (err == IED_ERROR_OK && LDs != nullptr) {
    LinkedList LogicalDevice = LinkedList_getNext(LDs);
    while (LogicalDevice != nullptr) {
      std::string LDName = (char*)LogicalDevice->data;
      LogicalDevice = LinkedList_getNext(LogicalDevice);
      temSGCBref = LDName + "/" + "LLN0.SGCB";
      read_result = IedConnection_readObject(temModel->conn->GetRunningConn(), &err,
                                             temSGCBref.c_str(), IEC61850_FC_SP);
      if (read_result != nullptr) {
        err = getSGCBFromMmsValue(read_result);
        if (err == IED_ERROR_OK) {
          SGCBRef = temSGCBref;
          deviceName = LDName;
          return true;
        }
      }
    }
    Info("board {} get SGCB failed", temModel->board.lock()->board_info_->resource_id);
    return false;
  }
}

std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> SettingGroupManager::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  std::shared_ptr<SettingGroupManager> SGManager =
      std::make_shared<SettingGroupManager>(iec61850Board->model);
  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>("settingGroupManager",
                                                                      SGManager);
}

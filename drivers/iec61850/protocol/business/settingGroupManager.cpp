
#include "settingGroupManager.h"

//
#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"
#include "internal/pkg/platform/platform.h"
#include "pkg/util/log/log.h"
#include "spot_value_manager.h"
#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

using defer = std::shared_ptr<void>;

SettingGroupManager::SettingGroupManager(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  run = false;
  hasSettingDataSet = false;
  mSGCB = std::make_shared<SettingGroupControllor>();
}

SettingGroupManager::~SettingGroupManager() {}

bool SettingGroupManager::readoperate() { return true; }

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
    //读激活区定值

    getMultipleSGValues(IEC61850_FC_SG, SGValues);
    sleep(1);
    {
      selectEditSG(SGCBRef, 3);
      auto pspot = SGValues.back();
      SGSpot spot;
      spot.activeValue = "true";
      spot.reference = pspot->reference;
      spot.type = pspot->type;
      std::list<SGSpot> spots;
      spots.emplace_back(spot);
      setMultipleSGValues(spots);
      confirmEditSGValues(SGCBRef);
      getMultipleSGValues(IEC61850_FC_SE, SGValues);
    }

    // getSGValues(IEC61850_FC_SG);
    //  //选择编辑区定值组
    //  selectEditSG(SGCBRef, 2);
    //  //设置定值
    //  if (!SGValues.empty()) {
    //    auto temSpot = SGValues.back();
    //    MmsValue* res = MmsValue_newBoolean(true);
    //    setEditSGValues(temSpot->reference, res);
    //    MmsValue_delete(res);
    //  }
    //  confirmEditSGValues(SGCBRef);
    //  selectEditSG(SGCBRef, 2);
    //  sleep(300);
    //  //读编辑区定值组
    //  getSGValues(IEC61850_FC_SE);
    //  //设置激活区定值组
    //  selectActiveSG(SGCBRef, 2);
    //  //读激活区定值组
    //  getSGValues(IEC61850_FC_SG);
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
  return false;
}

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
  if (checkMmsType(origin, 0) != MMS_UNSIGNED) return IED_ERROR_TYPE_INCONSISTENT;
  if (checkMmsType(origin, 1) != MMS_UNSIGNED) return IED_ERROR_TYPE_INCONSISTENT;
  if (checkMmsType(origin, 2) != MMS_UNSIGNED) return IED_ERROR_TYPE_INCONSISTENT;
  if (checkMmsType(origin, 3) != MMS_BOOLEAN) return IED_ERROR_TYPE_INCONSISTENT;
  if (checkMmsType(origin, 4) != MMS_UTC_TIME) return IED_ERROR_TYPE_INCONSISTENT;

  mSGCB->numOfSGs = MmsValue_toUint32(MmsValue_getElement(origin, 0));
  mSGCB->actSG = MmsValue_toUint32(MmsValue_getElement(origin, 1));
  mSGCB->editSG = MmsValue_toUint32(MmsValue_getElement(origin, 2));
  mSGCB->cnfEdit = MmsValue_getBoolean(MmsValue_getElement(origin, 3));
  mSGCB->timestamp = MmsValue_getUtcTimeInMs(MmsValue_getElement(origin, 4));
  return IED_ERROR_OK;
}

MmsType SettingGroupManager::checkMmsType(MmsValue* value, int index) {
  MmsValue* element = MmsValue_getElement(value, index);

  if (element == nullptr) return MmsType::MMS_DATA_ACCESS_ERROR;

  return MmsValue_getType(element);
}

bool SettingGroupManager::mmsValueToString(MmsValue* value, std::string& result) {
  auto temModel = model.lock();
  if (value == nullptr) {
    return false;
  }
  switch (MmsValue_getType(value)) {
    case MmsType::MMS_FLOAT: {
      result = std::to_string(MmsValue_toFloat(value));
      break;
    }
    case MmsType::MMS_INTEGER: {
      result = std::to_string(MmsValue_toInt64(value));
      break;
    }
    case MmsType::MMS_BOOLEAN: {
      result = std::to_string(MmsValue_getBoolean(value));
      break;
    }
    case MmsType::MMS_VISIBLE_STRING:
    case MmsType::MMS_STRING: {
      result = MmsValue_toString(value);
      break;
    }
    case MmsType::MMS_UTC_TIME: {
      result = std::to_string(MmsValue_getUtcTimeInMs(value));
      break;
    }
    default:
      Debug("board {},MmstoString undefined settingValue Type: {}",
            temModel->board.lock()->board_info_->resource_id, MmsValue_getType(value));
      return false;
      break;
  }
  return true;
}

//转换失败返回空指针
MmsValue* SettingGroupManager::stringToMmsValue(const std::string& val, MmsType type) {
  MmsValue* res = nullptr;
  try {
    switch (type) {
      case MmsType::MMS_FLOAT: {
        res = MmsValue_newFloat(std::stof(val));
        break;
      }
      case MmsType::MMS_INTEGER: {
        res = MmsValue_newInteger(std::stoi(val));
        break;
      }
      case MmsType::MMS_BOOLEAN: {
        bool boolVal;
        if (val == "false")
          boolVal = false;
        else if (val == "true")
          boolVal = true;
        else
          break;
        res = MmsValue_newBoolean(boolVal);
        break;
      }
      case MmsType::MMS_VISIBLE_STRING: {
        res = MmsValue_newVisibleString(val.c_str());
        break;
      }
      case MmsType::MMS_STRING: {
        res = MmsValue_newMmsString(val.c_str());
        break;
      }
      case MmsType::MMS_UTC_TIME: {
        res = MmsValue_newUtcTimeByMsTime(std::strtoull(val.c_str(), NULL, 10));
        break;
      }
      default:
        Debug("board {},stringtoMms undefined settingValue Type: {}",
              model.lock()->board.lock()->board_info_->resource_id, type);
        break;
    }

  } catch (const std::exception& e) {
    Error("board {} string to MmsValue failed: {}", model.lock()->board.lock()->board_info_->resource_id, e.what());
    return res;
  }

  return res;
}

IedClientError SettingGroupManager::getSGValuesFromMmsValue(MmsValue* origin, std::list<std::shared_ptr<SGSpot>>& spots, FunctionalConstraint fc) {
  if (origin == nullptr) {
    return IED_ERROR_OBJECT_DOES_NOT_EXIST;
  }

  if (MmsValue_getType(origin) == MMS_DATA_ACCESS_ERROR) {
    Debug("DEBUG_IED_CLIENT: getRCBValues returned data-access-error");
    return IED_ERROR_OBJECT_ACCESS_UNSUPPORTED;
  }

  if (MmsValue_getType(origin) != MMS_STRUCTURE && MmsValue_getType(origin) != MMS_ARRAY) {
    Debug("DEBUG_IED_CLIENT: getRCBValues returned wrong type!\n");
    return IED_ERROR_UNKNOWN;
  }

  uint i = 0;
  for (auto spot : spots) {
    if (checkMmsType(origin, i) != MMS_DATA_ACCESS_ERROR) {
      MmsValue* value = nullptr;
      value = MmsValue_getElement(origin, i);
      if (value == nullptr) {
        return IED_ERROR_TYPE_INCONSISTENT;
      }

      if (spot->type == MMS_DATA_ACCESS_ERROR)
        spot->type = MmsValue_getType(value);

      if (fc == IEC61850_FC_SG)
        mmsValueToString(value, spot->activeValue);
      else if (fc == IEC61850_FC_SE)
        mmsValueToString(value, spot->editValue);
    } else
      return IED_ERROR_TYPE_INCONSISTENT;
    i++;
  }
  return IED_ERROR_OK;
}

void SettingGroupManager::SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::settingGroupService::SettingGroup_Property* property) {
  property->set_display_name(sgSpot.name);
  property->set_name(sgSpot.reference);
}

void SettingGroupManager::SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::settingGroupService::SettingGroupPreset_PropertyValue* property) {
  property->set_name(sgSpot.reference);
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
      std::string duVal;
      //获取定值点
      getDataByFC(doName, IEC61850_FC_SG, SGValues, 0, duVal);
      duVal.clear();
      //获取参数设置点
      getDataByFC(doName, IEC61850_FC_SP, SETValues, 0, duVal);
    }
  }
  if (dataObjects != nullptr) {
    LinkedList_destroy(dataObjects);
    dataObjects = nullptr;
  }
}

//递归解析DO中指定功能约束的DA，一直解到最下层取出地址，测点存入链表
void SettingGroupManager::getDataByFC(const std::string& doRef, FunctionalConstraint FC, std::list<std::shared_ptr<SGSpot>>& result, int deep, std::string& name) {
  IedClientError error;
  auto temModel = model.lock();
  auto temboard = temModel->board.lock();
  if (temboard == nullptr) return;
  LinkedList dataAttributes = IedConnection_getDataDirectoryByFC(temModel->conn->GetRunningConn(),
                                                                 &error, doRef.c_str(), FC);

  if (dataAttributes != nullptr) {
    LinkedList dataAttribute = LinkedList_getNext(dataAttributes);
    //当前DO下有需要的DA则检查是否存在dU描述
    if (deep == 0) {
      LinkedList dUs = IedConnection_getDataDirectoryByFC(temModel->conn->GetRunningConn(),
                                                          &error, doRef.c_str(), IEC61850_FC_DC);
      if (dUs != nullptr) {
        LinkedList dU = LinkedList_getNext(dUs);
        while (dU != nullptr) {
          std::string nameStr = (char*)dU->data;
          if (nameStr == "dU") {
            nameStr = doRef + "." + nameStr;
            MmsValue* valOfdU = IedConnection_readObject(temModel->conn->GetRunningConn(), &error, nameStr.c_str(), IEC61850_FC_DC);
            mmsValueToString(valOfdU, name);
            if (valOfdU != nullptr) {
              MmsValue_delete(valOfdU);
              valOfdU = nullptr;
            }
            break;
          } else
            dU = LinkedList_getNext(dU);
        }
      }

      if (dUs != nullptr) {
        LinkedList_destroy(dUs);
        dUs = nullptr;
      }
    }
    //本层是最后一层时再调用函数返回是空的则构建测点值数据，深度不为0防止解析不含所需DA的DO
    if (dataAttribute == nullptr && deep != 0) {
      std::shared_ptr<SGSpot> sgSpot = std::make_shared<SGSpot>();
      // sgSpot->id = temboard->board_info_->resource_id + "_" + std::to_string(SGSpot::spotNum);
      sgSpot->name = name;
      sgSpot->reference = doRef;
      result.emplace_back(sgSpot);
      std::cout << "doref: " << doRef << " " << sgSpot->name << std::endl;
    }
    while (dataAttribute != nullptr) {
      std::string daName = (char*)dataAttribute->data;
      daName = doRef + "." + daName;
      dataAttribute = LinkedList_getNext(dataAttribute);
      getDataByFC(daName, FC, result, deep + 1, name);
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
      // sgSpot->id = temBoard->board_info_->resource_id + "_" + std::to_string(SGSpot::spotNum);
      sgSpot->reference = dataSetMemberRef;
      SGValues.emplace_back(sgSpot);
      std::cout << "dataSetMemberRef: " << dataSetMemberRef << " " << sgSpot->name << std::endl;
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
  MmsValue_delete(actSGValue);
  return err;
}

IedClientError SettingGroupManager::selectEditSG(const std::string& SGCBRef, int num) {
  auto temModel = model.lock();
  IedClientError err;
  MmsValue* editSGValue = MmsValue_newUnsignedFromUint32(num);
  std::string reference = SGCBRef + ".EditSG";
  IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, reference.c_str(),
                            IEC61850_FC_SP, editSGValue);
  MmsValue_delete(editSGValue);
  return err;
}

IedClientError SettingGroupManager::setEditSGValues(const std::string& ref, MmsValue* value) {
  auto temModel = model.lock();
  IedClientError err;
  if (value == nullptr || MmsValue_getType(value) == MMS_DATA_ACCESS_ERROR) {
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
    spot->type = MmsValue_getType(readResult);
    mmsValueToString(readResult, val);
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

IedClientError SettingGroupManager::getMultipleSGValues(FunctionalConstraint fc, std::list<std::shared_ptr<SGSpot>>& spotList) {
  auto temModel = model.lock();
  IedClientError error;
  LinkedList dataAttributes = LinkedList_create();
  for (auto sgSpot : SGValues) {
    char* daRef = (char*)malloc(sgSpot->reference.length() + 1);
    strcpy(daRef, sgSpot->reference.c_str());
    LinkedList_add(dataAttributes, daRef);
  }

  MmsValue* readResult = nullptr;
  readResult = IedConnection_readMultipleObject(temModel->conn->GetRunningConn(), &error, dataAttributes, fc);
  getSGValuesFromMmsValue(readResult, spotList, fc);

  if (readResult != nullptr) {
    MmsValue_delete(readResult);
  }
  if (dataAttributes != nullptr) {
    LinkedList_destroy(dataAttributes);
  }
  return error;
}

IedClientError SettingGroupManager::setMultipleSGValues(std::list<SGSpot>& spots) {
  if (spots.size() <= 0) {
    return IED_ERROR_UNKNOWN;
  }
  auto temModel = model.lock();
  IedClientError error;
  LinkedList dataAttributes = LinkedList_create();
  LinkedList mmsValues = LinkedList_create();

  for (auto spot : spots) {
    char* daRef = (char*)malloc(spot.reference.length() + 1);
    strcpy(daRef, spot.reference.c_str());
    LinkedList_add(dataAttributes, daRef);
    MmsValue* value = stringToMmsValue(spot.activeValue, spot.type);
    if (value == nullptr)
      return IED_ERROR_UNKNOWN;
    LinkedList_add(mmsValues, value);
  }

  IedConnection_writeMultipleObject(temModel->conn->GetRunningConn(), &error, dataAttributes, mmsValues, NULL, IEC61850_FC_SE);

  return error;
}

int SettingGroupManager::ListSettingGroups(std::string& requestJson, std::string& result) {
  if (!run)
    restart();

  if (!run)
    return NOT_EXIST_ERROR;

  google::protobuf::StringPiece sp(requestJson);
  ListSettingGroupsRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty()) {
    return PARAMS_ERROR;
  }

  //定值功能初始化正常，直接组包
  ListSettingGroupsResponse response;
  SettingGroup settingGroup;
  settingGroup.set_name(SGCBRef);

  for (auto sgSpot : SGValues) {
    SGSpotToMessage(*sgSpot, settingGroup.add_properties());
  }
  for (uint i = 1; i <= mSGCB->numOfSGs; i++) {
    if (i == mSGCB->actSG) {
    }
  }
  std::string temResult;
  google::protobuf::util::MessageToJsonString(response, &temResult);
  result = temResult;
  return SUCCESS_X;
}

int SettingGroupManager::GetSettingGroupPreset(std::string& requestJson, std::string& result) {
  if (!run) {
    return NOT_EXIST_ERROR;
  }
  google::protobuf::StringPiece sp(requestJson);
  GetSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty() || request.setting_group_preset_name().empty()) {
    return PARAMS_ERROR;
  }
  uint number;
  try {
    number = std::stoi(request.setting_group_preset_name().data());
  } catch (const std::invalid_argument& e) {
    Error("board {} get settingGroup failed,invalid param: {}", model.lock()->board.lock()->board_info_->resource_id, e.what());
    return PARAMS_ERROR;
  }
  IedClientError error;
  error = selectEditSG(SGCBRef, number);
  if (error != IED_ERROR_OK)
    return ACTION_ERROR;
  error = getMultipleSGValues(IEC61850_FC_SE, SGValues);
  if (error != IED_ERROR_OK)
    return ACTION_ERROR;

  //读取定值成功，开始组包
  SettingGroupPreset response;
  response.set_name(request.setting_group_preset_name().data());
  response.set_display_name(request.setting_group_preset_name().data());
  for (auto sgSpot : SGValues) {
    SGSpotToMessage(*sgSpot, response.add_property_values());
    // TODO赋值
  }
  std::string temResult;
  google::protobuf::util::MessageToJsonString(response, &temResult);
  result = temResult;
  return SUCCESS_X;
}

int SettingGroupManager::BeginUpdateSettingGroupPreset(std::string& requestJson, std::string& result) {
  if (!run) {
    return NOT_EXIST_ERROR;
  }
  google::protobuf::StringPiece sp(requestJson);
  BeginUpdateSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty()) {
    return PARAMS_ERROR;
  }
  // request.setting_group_preset().name();
  // todo: 判断token

  IedClientError error;
}

int SettingGroupManager::CommitUpdateSettingGroupPreset(std::string& requestJson, std::string& result) {
  if (!run) {
    return NOT_EXIST_ERROR;
  }
  google::protobuf::StringPiece sp(requestJson);
  CommitUpdateSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty() || request.token().empty()) {
    return PARAMS_ERROR;
  }
  // todo: 判断token

  IedClientError error;
  //整定
  //如果SGCBname没有就用默认的
  if (request.setting_group_name().empty())
    error = confirmEditSGValues(SGCBRef);
  else
    error = confirmEditSGValues(request.setting_group_name().data());

  if (error == IED_ERROR_OK)
    return SUCCESS_X;

  return ACTION_ERROR;
}

int SettingGroupManager::EnableSettingGroupPreset(std::string& requestJson, std::string& result) {
  if (!run) {
    return NOT_EXIST_ERROR;
  }
  google::protobuf::StringPiece sp(requestJson);
  EnableSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty() || request.setting_group_preset_name().empty()) {
    return PARAMS_ERROR;
  }

  IedClientError error;

  uint number = 0;
  try {
    number = std::stoi(request.setting_group_preset_name().data());
  } catch (const std::invalid_argument& e) {
    Error("board {} select active settingGroup failed,invalid param: {}", model.lock()->board.lock()->board_info_->resource_id, e.what());
    return PARAMS_ERROR;
  }

  //激活
  //如果SGCBname没有就用默认的
  if (request.setting_group_name().empty())
    error = selectActiveSG(SGCBRef, number);
  else
    error = selectActiveSG(request.setting_group_name().data(), number);

  if (error == IED_ERROR_OK)
    return SUCCESS_X;

  return ACTION_ERROR;
}
std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> SettingGroupManager::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  std::shared_ptr<SettingGroupManager> SGManager =
      std::make_shared<SettingGroupManager>(iec61850Board->model);
  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>("settingGroupManager",
                                                                      SGManager);
}

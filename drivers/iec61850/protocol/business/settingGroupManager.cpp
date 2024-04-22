
#include "settingGroupManager.h"

//
#include <absl/strings/numbers.h>

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"
#include "pkg/util/log/log.h"
#include "spot_value_manager.h"
#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

using defer = std::shared_ptr<void>;

SettingGroupManager::SettingGroupManager(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  run = false;
  hasSettingDataSet = false;
  mSGCB = std::make_unique<SettingGroupControllor>();
}

SettingGroupManager::~SettingGroupManager() {}

bool SettingGroupManager::readoperate() { return true; }

bool SettingGroupManager::collect() {
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  auto temModel = this->model.lock();
  if (temModel->conn == nullptr || temModel->conn->getTerminalFlag() == false) {
    return false;
  }

  this->readoperate();
  return true;
}

bool SettingGroupManager::start() {
  //业务启动时暂不初始化,等到接口调用再初始化
  return true;
}

bool SettingGroupManager::exit() {
  Info("{} called", __FUNCTION__);
  run = false;
  SGCBRef = "";
  deviceNames.clear();
  token = "";
  SGValues.clear();
  SETValues.clear();
  settingGroupRefTOType.clear();
  SETValuesRefTOType.clear();
  return true;
}

bool SettingGroupManager::restart() {
  Info("{} called", __FUNCTION__);
  run = false;
  SGCBRef = "";
  deviceNames.clear();
  token = "";
  SGValues.clear();
  SETValues.clear();
  settingGroupRefTOType.clear();
  SETValuesRefTOType.clear();
  start();
  return true;
}

bool SettingGroupManager::init() {
  auto temModel = model.lock();
  //连接中断则初始化失败
  if (!temModel->conn->available()) {
    run = false;
    return false;
  }
  getSGCBFromModel();
  for (auto& ld : deviceNames) {
    parseLogicalDevice(ld);
  }
  // //读定值控制块
  getSGCBValues(SGCBRef, IEC61850_FC_SP);
  // //读激活区定值
  getMultipleSGValues(IEC61850_FC_SG, SGValues);
  // 读参数设置值
  for (auto par : SETValues) {
    getMultipleSGValues(IEC61850_FC_SP, par.second);
    for (auto settingSpot : par.second)
      SETValuesRefTOType.emplace(settingSpot->reference, settingSpot->type);
  }

  for (auto sgSpot : SGValues) {
    settingGroupRefTOType.emplace(sgSpot->reference, sgSpot->type);
  }
  run = true;
  return true;
}

bool SettingGroupManager::getSGCBFromModel() {
  auto temModel = model.lock();
  IedClientError err;
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return false;
  }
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
  //获取device列表
  if (err == IED_ERROR_OK && LDs != nullptr) {
    LinkedList ld = LinkedList_getNext(LDs);
    while (ld != nullptr) {
      std::string LDName = (char*)ld->data;
      deviceNames.emplace_back(LDName);
      ld = LinkedList_getNext(ld);
    }
  }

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
    case MmsType::MMS_UNSIGNED: {
      result = std::to_string(MmsValue_toUint32(value));
      break;
    }
    default:
      Debug("board {},MmstoString undefined settingValue Type: {}",
            temModel->board.lock()->board_info_->resource_id, MmsValue_getType(value));
      return false;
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
        res = MmsValue_newIntegerFromInt64(std::strtoll(val.c_str(), NULL, 10));
        break;
      }
      case MmsType::MMS_BOOLEAN: {
        bool boolVal;
        if (val == "0")
          boolVal = false;
        else if (val == "1")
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
      case MmsType::MMS_UNSIGNED: {
        std::string tem = val;
        int num;
        if (absl::SimpleAtoi(tem, &num)) {
          res = MmsValue_newUnsignedFromUint32(num);
        }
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

      mmsValueToString(value, spot->propertyValue);

    } else
      return IED_ERROR_TYPE_INCONSISTENT;
    i++;
  }
  return IED_ERROR_OK;
}

void SettingGroupManager::SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::setting_group::SettingGroup_Property* property) {
  property->set_display_name(sgSpot.name);
  property->set_name(sgSpot.reference);
  property->set_unit(sgSpot.unit);
  std::string type;
  switch (sgSpot.type) {
    case MmsType::MMS_FLOAT: {
      type = std::to_string(SGValueType::FloatRules);
      break;
    }
    case MmsType::MMS_INTEGER: {
      type = std::to_string(SGValueType::Int32Rules);
      break;
    }
    case MmsType::MMS_BOOLEAN: {
      type = std::to_string(SGValueType::BoolRules);
      break;
    }
    case MmsType::MMS_VISIBLE_STRING:
    case MmsType::MMS_STRING: {
      type = std::to_string(SGValueType::StringRules);
      break;
    }
    case MmsType::MMS_UTC_TIME: {
      type = std::to_string(SGValueType::TimestampRules);
      break;
    }
    case MmsType::MMS_UNSIGNED: {
      type = std::to_string(SGValueType::UInt32Rules);
      break;
    }
    default:
      type = std::to_string(SGValueType::StringRules);
      break;
  }
  property->set_value_type(type);
}

void SettingGroupManager::SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::setting_group::SettingGroupPreset_PropertyValue* property) {
  property->set_name(sgSpot.reference);
  property->set_value(sgSpot.propertyValue);
}

void SettingGroupManager::SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::setting::ListSetpointsResponse_Property* property) {
  property->set_name(sgSpot.reference);
  property->set_display_name(sgSpot.name);
  property->set_unit(sgSpot.unit);
  std::string type;
  switch (sgSpot.type) {
    case MmsType::MMS_FLOAT: {
      type = std::to_string(SGValueType::FloatRules);
      break;
    }
    case MmsType::MMS_INTEGER: {
      type = std::to_string(SGValueType::Int32Rules);
      break;
    }
    case MmsType::MMS_BOOLEAN: {
      type = std::to_string(SGValueType::BoolRules);
      break;
    }
    case MmsType::MMS_VISIBLE_STRING:
    case MmsType::MMS_STRING: {
      type = std::to_string(SGValueType::StringRules);
      break;
    }
    case MmsType::MMS_UTC_TIME: {
      type = std::to_string(SGValueType::TimestampRules);
      break;
    }
    case MmsType::MMS_UNSIGNED: {
      type = std::to_string(SGValueType::UInt32Rules);
      break;
    }
    default:
      type = std::to_string(SGValueType::StringRules);
      break;
  }
  property->set_value_type(type);
}

void SettingGroupManager::SGSpotToMessage(const SGSpot& sGSpot, internal::pkg::proto::setting::Setpoint* property) {
  property->set_name(sGSpot.reference);
  property->set_value(sGSpot.propertyValue);
}

void SettingGroupManager::loadSettingGroupPreset(uint num, internal::pkg::proto::setting_group::SettingGroupPreset* settingGroupPreset) {
  settingGroupPreset->set_name(std::to_string(num));
  settingGroupPreset->set_display_name(std::to_string(num));
}

void SettingGroupManager::MessageToSGSpot(SGSpot& sgSpot, const internal::pkg::proto::setting_group::SettingGroupPreset_PropertyValue* property) {
  sgSpot.reference = property->name();
  sgSpot.propertyValue = property->value();
  auto it = settingGroupRefTOType.find(sgSpot.reference);
  if (it != settingGroupRefTOType.end()) {
    sgSpot.type = settingGroupRefTOType[sgSpot.reference];
  }
}

void SettingGroupManager::MessageToSGSpot(SGSpot& sgSpot, const internal::pkg::proto::setting::Setpoint* property) {
  sgSpot.reference = property->name();
  sgSpot.propertyValue = property->value();
  auto it = SETValuesRefTOType.find(sgSpot.reference);
  if (it != SETValuesRefTOType.end()) {
    sgSpot.type = SETValuesRefTOType[sgSpot.reference];
  }
}

void SettingGroupManager::parseLogicalDevice(const std::string& refOfLD) {
  auto temModel = model.lock();
  IedClientError err;
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return;
  }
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

  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return;
  }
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
      std::string unitVal;
      // 1:获取定值点
      getDataByFC(doName, IEC61850_FC_SG, SGValues, 0, duVal, unitVal);
      duVal.clear();
      unitVal.clear();
      // 2:获取参数设置点
      size_t pos = ln.find('/');
      if (pos == std::string::npos)
        continue;
      std::string ldName = ln.substr(0, pos);
      auto par = SETValues.find(ldName);
      if (par != SETValues.end()) {
        getDataByFC(doName, IEC61850_FC_SP, par->second, 0, duVal, unitVal);
      } else {
        std::list<std::shared_ptr<SGSpot>> temSpots;
        getDataByFC(doName, IEC61850_FC_SP, temSpots, 0, duVal, unitVal);
        SETValues.emplace(ldName, temSpots);
      }
    }
  }
  if (dataObjects != nullptr) {
    LinkedList_destroy(dataObjects);
    dataObjects = nullptr;
  }
}

//递归解析DO中指定功能约束的DA，一直解到最下层取出地址，测点存入链表
void SettingGroupManager::getDataByFC(const std::string& doRef, FunctionalConstraint FC, std::list<std::shared_ptr<SGSpot>>& result, int deep, std::string& name, std::string& unitName) {
  IedClientError error;
  auto temModel = model.lock();
  auto temboard = temModel->board.lock();
  if (temboard == nullptr) return;
  LinkedList dataAttributes = IedConnection_getDataDirectoryByFC(temModel->conn->GetRunningConn(),
                                                                 &error, doRef.c_str(), FC);

  if (dataAttributes != nullptr) {
    LinkedList dataAttribute = LinkedList_getNext(dataAttributes);
    //当前DO下有需要的DA则检查是否存在dU描述和unit单位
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
      LinkedList units = IedConnection_getDataDirectoryByFC(temModel->conn->GetRunningConn(), &error, doRef.c_str(), IEC61850_FC_CF);
      if (units != nullptr) {
        LinkedList unit = LinkedList_getNext(units);
        while (unit != nullptr) {
          std::string nameStr = (char*)unit->data;
          if (nameStr == "units") {
            nameStr = doRef + "." + nameStr + ".SIUnit";
            MmsValue* mmsUnit = IedConnection_readObject(temModel->conn->GetRunningConn(), &error, nameStr.c_str(), IEC61850_FC_CF);
            int unitCode = MmsValue_toInt32(mmsUnit);
            unitName = getUnit(unitCode);
            if (mmsUnit != nullptr) {
              MmsValue_delete(mmsUnit);
              mmsUnit = nullptr;
            }
            break;
          } else
            unit = LinkedList_getNext(unit);
        }
      }
      if (units != nullptr) {
        LinkedList_destroy(units);
        units = nullptr;
      }
    }
    //本层是最后一层时再调用函数返回是空的则构建测点值数据，深度不为0防止解析不含所需DA的DO
    if (dataAttribute == nullptr && deep != 0) {
      std::shared_ptr<SGSpot> sgSpot = std::make_shared<SGSpot>();
      // sgSpot->id = temboard->board_info_->resource_id + "_" + std::to_string(SGSpot::spotNum);
      sgSpot->name = name;
      sgSpot->reference = doRef;
      sgSpot->unit = unitName;
      // FC是SP时，找到SGCB下面的点则抛弃
      if (FC == IEC61850_FC_SP && doRef.find(".SGCB.") != std::string::npos) {
        // do nothing
      } else {
        result.emplace_back(sgSpot);
      }
    }
    while (dataAttribute != nullptr) {
      std::string daName = (char*)dataAttribute->data;
      daName = doRef + "." + daName;
      dataAttribute = LinkedList_getNext(dataAttribute);
      getDataByFC(daName, FC, result, deep + 1, name, unitName);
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
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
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
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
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
    }
    dataSetMember = LinkedList_getNext(dataSetMember);
  }
  hasSettingDataSet = true;
  return IED_ERROR_OK;
}

IedClientError SettingGroupManager::selectActiveSG(const std::string& SGCBRef, int num) {
  auto temModel = model.lock();
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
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
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
  IedClientError err;
  MmsValue* editSGValue = MmsValue_newUnsignedFromUint32(num);
  std::string reference = SGCBRef + ".EditSG";
  IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, reference.c_str(),
                            IEC61850_FC_SP, editSGValue);
  MmsValue_delete(editSGValue);
  return err;
}

IedClientError SettingGroupManager::setEditSGValues(const std::string& ref, MmsValue* value, FunctionalConstraint fc) {
  auto temModel = model.lock();
  IedClientError err;
  if (value == nullptr || MmsValue_getType(value) == MMS_DATA_ACCESS_ERROR) {
    return IED_ERROR_UNKNOWN;
  }
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
  IedConnection_writeObject(temModel->conn->GetRunningConn(), &err, ref.c_str(), fc,
                            value);
  return err;
}

IedClientError SettingGroupManager::confirmEditSGValues(const std::string& SGCBRef) {
  auto temModel = model.lock();
  MmsValue* confirmValue = MmsValue_newBoolean(true);
  std::string reference = SGCBRef + ".CnfEdit";
  IedClientError error;
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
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
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
  for (auto spot : SGValues) {
    readResult = IedConnection_readObject(temModel->conn->GetRunningConn(), &error,
                                          spot->reference.c_str(), fc);
    if (readResult == nullptr) continue;
    std::string val;
    spot->type = MmsValue_getType(readResult);
    mmsValueToString(readResult, val);

    spot->propertyValue = val;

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
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
  readResult =
      IedConnection_readObject(temModel->conn->GetRunningConn(), &error, SGCBRef.c_str(), fc);
  if (error != IED_ERROR_OK) {
    Error("board {} get SGCB failed, IedClientError:{},SGCB:{}",
          temModel->board.lock()->board_info_->resource_id, error, SGCBRef);
    return error;
  }
  error = getSGCBFromMmsValue(readResult);
  return error;
}

IedClientError SettingGroupManager::getMultipleSGValues(FunctionalConstraint fc, std::list<std::shared_ptr<SGSpot>>& spotList) {
  auto temModel = model.lock();
  IedClientError error;
  LinkedList dataAttributes = LinkedList_create();
  for (auto sgSpot : spotList) {
    char* daRef = (char*)malloc(sgSpot->reference.length() + 1);
    //提前分配好空间
    strncpy(daRef, sgSpot->reference.c_str(), sgSpot->reference.length());  // NOSONAR
    LinkedList_add(dataAttributes, daRef);
  }

  MmsValue* readResult = nullptr;
  defer _{nullptr, [&](...) {
            if (readResult != nullptr) {
              MmsValue_delete(readResult);
              readResult = nullptr;
            }
            if (dataAttributes != nullptr) {
              LinkedList_destroy(dataAttributes);
              dataAttributes = nullptr;
            }
          }};
  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }
  readResult = IedConnection_readMultipleObject(temModel->conn->GetRunningConn(), &error, dataAttributes, fc);
  getSGValuesFromMmsValue(readResult, spotList, fc);

  return error;
}

IedClientError SettingGroupManager::setMultipleSGValues(FunctionalConstraint fc, std::list<SGSpot>& spots, std::list<bool>& result) {
  if (spots.size() <= 0) {
    return IED_ERROR_UNKNOWN;
  }
  auto temModel = model.lock();
  IedClientError error;
  LinkedList dataAttributes = LinkedList_create();
  LinkedList mmsValues = LinkedList_create();

  defer _{nullptr, [&](...) {
            if (dataAttributes != nullptr) {
              LinkedList_destroy(dataAttributes);
              dataAttributes = nullptr;
            }
            if (mmsValues != nullptr) {
              LinkedList_destroyDeep(mmsValues, (LinkedListValueDeleteFunction)MmsValue_delete);
              dataAttributes = nullptr;
            }
          }};

  for (auto spot : spots) {
    //提前分配好空间
    char* daRef = (char*)malloc(spot.reference.length() + 1);
    strncpy(daRef, spot.reference.c_str(), spot.reference.length());  // NOSONAR
    LinkedList_add(dataAttributes, daRef);
    MmsValue* value = stringToMmsValue(spot.propertyValue, spot.type);
    if (value == nullptr)
      return IED_ERROR_TYPE_UNSUPPORTED;
    LinkedList_add(mmsValues, value);
  }

  if (!temModel->conn->available()) {
    Error("IEC61850 server not connnected !");
    return IED_ERROR_NOT_CONNECTED;
  }

  IedConnection_writeMultipleObject(temModel->conn->GetRunningConn(), &error, dataAttributes, mmsValues, fc);

  return error;
}

int SettingGroupManager::ListSettingGroups(const std::string& requestJson, std::string& result) {
  Info("board: {} ,{} called", model.lock()->board.lock()->board_info_->resource_id, __FUNCTION__);
  Info("request: {}", requestJson);
  if (!run) {
    restart();
    init();
  }
  auto temModel = model.lock();

  if (!run || !temModel->conn->available())
    return TRANSFER_CONNECT_ERROR;

  google::protobuf::StringPiece sp(requestJson);
  ListSettingGroupsRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty()) {
    return PARAMS_ERROR;
  }

  defer _{nullptr, [&](...) {
            //操作结束取消选择
            selectEditSG(SGCBRef, 0);
          }};
  getSGCBValues(SGCBRef, IEC61850_FC_SP);

  //定值功能初始化正常，直接组包
  ListSettingGroupsResponse response;
  if (!SGValues.empty()) {
    internal::pkg::proto::setting_group::SettingGroup settingGroup;
    settingGroup.set_name(SGCBRef);

    for (auto sgSpot : SGValues) {
      SGSpotToMessage(*sgSpot, settingGroup.add_properties());
    }
    for (uint i = 1; i <= mSGCB->numOfSGs; i++) {
      loadSettingGroupPreset(i, settingGroup.add_presets());
    }
    response.add_setting_groups()->CopyFrom(settingGroup);
  }
  std::string temResult;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  google::protobuf::util::MessageToJsonString(response, &temResult, jsop);
  result = temResult;
  return SUCCESS_X;
}

int SettingGroupManager::GetSettingGroupPreset(const std::string& requestJson, std::string& result) {
  Info("board: {} ,{} called", model.lock()->board.lock()->board_info_->resource_id, __FUNCTION__);
  Info("request: {}", requestJson);
  auto temModel = model.lock();
  if (!run || !temModel->conn->available()) {
    return NOT_EXIST_ERROR;
  }
  if (SGValues.empty())
    return RESOURCE_EMPTY_ERROR;
  // json转Message
  google::protobuf::StringPiece sp(requestJson);
  GetSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty() || request.setting_group_preset_name().empty()) {
    return PARAMS_ERROR;
  }
  defer _{nullptr, [&](...) {
            //操作结束取消选择
            selectEditSG(SGCBRef, 0);
          }};
  //获取参数，定值组号
  uint number;
  try {
    number = std::stoi(request.setting_group_preset_name().data());
  } catch (const std::invalid_argument& e) {
    Error("board {} get settingGroup failed,invalid param: {}",
          model.lock()->board.lock()->board_info_->resource_id, request.setting_group_preset_name().data());
    return PARAMS_ERROR;
  }
  //选择该组放入编辑区，读定值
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
  }
  std::string temResult;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  google::protobuf::util::MessageToJsonString(response, &temResult, jsop);
  result = temResult;
  return SUCCESS_X;
}

int SettingGroupManager::GetEnableSettingGroupPreset(const std::string& requestJson, std::string& result) {
  Info("board: {} ,{} called", model.lock()->board.lock()->board_info_->resource_id, __FUNCTION__);
  Info("request: {}", requestJson);
  auto temModel = model.lock();
  if (!run || !temModel->conn->available())
    return TRANSFER_CONNECT_ERROR;
  if (SGValues.empty())
    return RESOURCE_EMPTY_ERROR;

  google::protobuf::StringPiece sp(requestJson);
  GetEnableSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty()) {
    return PARAMS_ERROR;
  }
  //操作结束取消选择
  defer _{nullptr, [&](...) { selectEditSG(SGCBRef, 0); }};
  IedClientError error;
  if (request.setting_group_name().empty())
    error = getSGCBValues(SGCBRef, IEC61850_FC_SP);
  else {
    error = getSGCBValues(request.setting_group_name().data(), IEC61850_FC_SP);
  }
  if (error != IED_ERROR_OK)
    return RESOURCE_EMPTY_ERROR;

  //获取定值控制块成功，直接组包
  GetEnableSettingGroupPresetResponse response;
  response.set_enable_setting_group_preset_name(std::to_string(mSGCB->actSG));
  google::protobuf::Timestamp timestamp;
  int64_t seconds = mSGCB->timestamp / 1000;
  int32_t naos = (mSGCB->timestamp % 1000) * 1000000;
  timestamp.set_seconds(seconds);
  timestamp.set_nanos(naos);
  response.mutable_last_preset_name_time()->CopyFrom(timestamp);

  std::string temResult;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  google::protobuf::util::MessageToJsonString(response, &temResult, jsop);
  result = temResult;
  return SUCCESS_X;
}

int SettingGroupManager::BeginUpdateSettingGroupPreset(const std::string& requestJson, std::string& result) {
  Info("board: {} ,{} called", model.lock()->board.lock()->board_info_->resource_id, __FUNCTION__);
  Info("request: {}", requestJson);
  auto temModel = model.lock();
  if (!run || !temModel->conn->available()) {
    return TRANSFER_CONNECT_ERROR;
  }
  if (SGValues.empty())
    return RESOURCE_EMPTY_ERROR;
  google::protobuf::StringPiece sp(requestJson);
  BeginUpdateSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty()) {
    return PARAMS_ERROR;
  }

  if (request.setting_group_preset().property_values().empty())
    return PARAMS_ERROR;

  //构建SGSpot列表
  std::list<SGSpot> temSGValues;
  for (const auto& propertyValue : request.setting_group_preset().property_values()) {
    SGSpot temSpot;
    MessageToSGSpot(temSpot, &propertyValue);
    temSGValues.emplace_back(temSpot);
  }
  //选择编辑区
  uint number = 0;
  try {
    number = std::stoi(request.setting_group_preset().name().data());
  } catch (const std::invalid_argument& e) {
    Error("board {} set settingGroupValues failed,invalid param: {}",
          model.lock()->board.lock()->board_info_->resource_id, request.setting_group_preset().name().data());
    return PARAMS_ERROR;
  }

  IedClientError error;
  //没有SGCB参数则用默认的
  if (request.setting_group_name().empty())
    error = selectEditSG(SGCBRef, number);
  else
    error = selectEditSG(request.setting_group_name().data(), number);
  if (error != IED_ERROR_OK)
    return ACTION_ERROR;
  std::list<bool> setResult;
  error = setMultipleSGValues(IEC61850_FC_SE, temSGValues, setResult);
  if (error != IED_ERROR_OK) {
    Error("board {} SetSGValues faild ,IedError :{}", model.lock()->board.lock()->board_info_->resource_id, error);
    return ACTION_ERROR;
  }

  //生成token
  BeginUpdateSettingGroupPresetResponse response;
  createToken(32, token);
  response.set_token(token);
  std::string temResult;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  google::protobuf::util::MessageToJsonString(response, &temResult, jsop);
  result = temResult;
  return SUCCESS_X;
}

int SettingGroupManager::CommitUpdateSettingGroupPreset(const std::string& requestJson, std::string& result) {
  Info("board: {} ,{} called", model.lock()->board.lock()->board_info_->resource_id, __FUNCTION__);
  Info("request: {}", requestJson);
  auto temModel = model.lock();
  if (!run || !temModel->conn->available()) {
    return TRANSFER_CONNECT_ERROR;
  }
  if (SGValues.empty())
    return RESOURCE_EMPTY_ERROR;
  google::protobuf::StringPiece sp(requestJson);
  CommitUpdateSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty() || request.token().empty()) {
    return PARAMS_ERROR;
  }
  // 判断token
  if (request.token() != this->token)
    return ACTION_INVALID_TOKEN;
  defer _{nullptr, [&](...) {
            //操作结束取消选择
            selectEditSG(SGCBRef, 0);
          }};

  IedClientError error;
  Info("token:{}", request.token().data());
  //整定
  //如果SGCBname没有就用默认的
  if (request.setting_group_name().empty())
    error = confirmEditSGValues(SGCBRef);
  else {
    error = confirmEditSGValues(request.setting_group_name().data());
    Info("SGCB param: {}", request.setting_group_name().data());
  }

  if (error == IED_ERROR_OK)
    return SUCCESS_X;

  return ACTION_ERROR;
}

int SettingGroupManager::EnableSettingGroupPreset(const std::string& requestJson, std::string& result) {
  Info("{} called", __FUNCTION__);
  Info("request: {}", requestJson);
  auto temModel = model.lock();
  if (!run || !temModel->conn->available()) {
    return TRANSFER_CONNECT_ERROR;
  }
  if (SGValues.empty())
    return RESOURCE_EMPTY_ERROR;
  google::protobuf::StringPiece sp(requestJson);
  EnableSettingGroupPresetRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty() || request.setting_group_preset_name().empty()) {
    return PARAMS_ERROR;
  }
  defer _{nullptr, [&](...) {
            //操作结束取消选择
            selectEditSG(SGCBRef, 0);
          }};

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

int SettingGroupManager::ListSettingValues(const std::string& requestJson, std::string& result) {
  Info("{} called", __FUNCTION__);
  Info("request: {}", requestJson);
  if (!run) {
    restart();
    init();
  }
  auto temModel = model.lock();
  if (!run || !temModel->conn->available()) {
    return TRANSFER_CONNECT_ERROR;
  }

  google::protobuf::StringPiece sp(requestJson);
  ListSetpointsRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);
  //校验格式
  if (request.name().empty()) {
    return PARAMS_ERROR;
  }

  //开始组包
  ListSetpointsResponse response;
  for (auto par : SETValues) {
    getMultipleSGValues(IEC61850_FC_SP, par.second);
    for (auto settingSpot : par.second) {
      SGSpotToMessage(*settingSpot, response.add_properties());
      SGSpotToMessage(*settingSpot, response.add_setpoints());
    }
  }

  std::string temResult;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  google::protobuf::util::MessageToJsonString(response, &temResult, jsop);
  result = temResult;
  return SUCCESS_X;
}

int SettingGroupManager::UpdateSettingValues(const std::string& requestJson, std::string& result) {
  Info("{} called", __FUNCTION__);
  Info("request: {}", requestJson);
  auto temModel = model.lock();
  if (!run || !temModel->conn->available()) {
    return TRANSFER_CONNECT_ERROR;
  }
  if (SETValues.empty())
    return RESOURCE_EMPTY_ERROR;
  google::protobuf::StringPiece sp(requestJson);
  BatchUpdateSetpointsRequest request;
  google::protobuf::util::JsonStringToMessage(sp, &request);

  //构建测点list
  std::list<SGSpot> temSettingValues;
  for (auto& propertyValue : request.setpoints()) {
    SGSpot temSpot;
    MessageToSGSpot(temSpot, &propertyValue);
    temSettingValues.emplace_back(temSpot);
  }

  //组合返回消息
  BatchUpdateSetpointsResponse response;
  bool flag = true;
  for (auto spot : temSettingValues) {
    IedClientError error;
    bool setResult = false;
    MmsValue* setVal = stringToMmsValue(spot.propertyValue, spot.type);
    if (setVal != nullptr) {
      error = setEditSGValues(spot.reference, setVal, IEC61850_FC_SP);
      if (error == IED_ERROR_OK)
        setResult = true;
    }

    BatchUpdateSetpointsResponse_Result singleResult;
    singleResult.set_name(spot.reference);
    singleResult.set_value(spot.propertyValue);
    Status status;
    if (setResult) {
      status.set_code(0);
      status.set_message("success");
    } else {
      status.set_code(2);
      status.set_message("failed");
      flag = false;
    }
    singleResult.mutable_error()->CopyFrom(status);
    response.add_results()->CopyFrom(singleResult);
  }
  std::string temResult;
  google::protobuf::util::JsonOptions jsop;
  jsop.always_print_primitive_fields = true;
  google::protobuf::util::MessageToJsonString(response, &temResult, jsop);
  result = temResult;
  if (flag)
    return SUCCESS_X;
  else
    return ACTION_ERROR;
}

void SettingGroupManager::createToken(int length, std::string& result) {
  //使用系统时钟作为随机数种子
  auto seed = std::chrono::system_clock::now().time_since_epoch().count();
  std::mt19937 gen(seed);  // NOSONAR
  //定义token字符集
  const std::string charset = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
  //从字符集值中随即生成指定长度的token
  result.clear();
  std::uniform_int_distribution<int> dist(0, charset.size() - 1);
  for (int i = 0; i < length; i++) {
    result += charset[dist(gen)];
  }
}

std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> SettingGroupManager::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  std::shared_ptr<SettingGroupManager> SGManager =
      std::make_shared<SettingGroupManager>(iec61850Board->model);
  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>("settingGroupManager",
                                                                      SGManager);
}

const std::unordered_map<int, std::string> uintMessages = {
    {1, ""},
    {2, "m"},
    {3, "kg"},
    {4, "s"},
    {5, "A"},
    {6, "K"},
    {7, "mol"},
    {8, "cd"},
    {9, "deg"},
    {10, "rad"},
    {11, "sr"},
    {21, "Gy"},
    {22, "q"},
    {23, "℃"},
    {24, "Sv"},
    {25, "F"},
    {26, "C"},
    {27, "S"},
    {28, "H"},
    {29, "V"},
    {30, "ohm"},
    {31, "J"},
    {32, "N"},
    {33, "Hz"},
    {34, "lx"},
    {35, "Lm"},
    {36, "Wb"},
    {37, "T"},
    {38, "W"},
    {39, "Pa"},
    {41, "㎡"},
    {42, "m³"},
    {43, "m/s"},
    {44, "m/s²"},
    {45, "m³/s"},
    {46, "m/m³"},
    {47, "M"},
    {48, "kg/m³"},
    {49, "㎡/s"},
    {50, "W/m·K"},
    {51, "J/K"},
    {52, "ppm"},
    {53, "1/s"},
    {54, "rad/s"},
    {61, "VA"},
    {62, "Watts"},
    {63, "Var"},
    {64, "phi"},
    {65, "cos(phi)"},
    {66, "Vs"},
    {67, "V²"},
    {68, "As"},
    {69, "A²"},
    {70, "A²t"},
    {71, "VAh"},
    {72, "Wh"},
    {73, "VArh"},
    {74, "V/Hz"},
    {75, "b/s"}};

std::string getUnit(int unitCode) {
  auto res = uintMessages.find(unitCode);
  if (res == uintMessages.end()) {
    return "";
  } else
    return res->second;
}
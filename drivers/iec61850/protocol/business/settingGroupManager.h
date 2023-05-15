#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "internal/pkg/proto/settingGroup/settingGroupService.pb.h"
//
#include "../iec61850Interface.h"
#include "board.h"
#include "iec61850_client.h"
#include "iec61850_model.h"
#include "iec61850basebusiness.h"
#include "mms_value.h"
class IEC61850Agent;
class IEC61850Board;
class IEC61850Model;

using google::protobuf::Empty;
using internal::pkg::proto::settingGroupService::BeginUpdateSettingGroupPresetRequest;
using internal::pkg::proto::settingGroupService::BeginUpdateSettingGroupPresetResponse;
using internal::pkg::proto::settingGroupService::CommitUpdateSettingGroupPresetRequest;
using internal::pkg::proto::settingGroupService::EnableSettingGroupPresetRequest;
using internal::pkg::proto::settingGroupService::GetSettingGroupPresetRequest;
using internal::pkg::proto::settingGroupService::ListSettingGroupsRequest;
using internal::pkg::proto::settingGroupService::ListSettingGroupsResponse;
using internal::pkg::proto::settingGroupService::SettingGroup;
using internal::pkg::proto::settingGroupService::SettingGroup_Property;
using internal::pkg::proto::settingGroupService::SettingGroupPreset;
using internal::pkg::proto::settingGroupService::SettingGroupPreset_PropertyValue;

/*
选择一个定值组到编辑区后将重置保留时间（当前时间+300秒），在这之后服务器将编辑区号置0，
不再保留编辑区，所以进行读取或者写入等涉及到编辑区的操作前需先选择编辑区。
*/

struct SettingGroupControllor {
  uint8_t actSG;
  uint8_t numOfSGs;
  uint8_t editSG; /* 0 at power-up */
  bool cnfEdit;   /* 确认编辑，false at power-up */
  uint64_t timestamp;
  SettingGroupControllor() {
    actSG = 0;
    numOfSGs = 0;
    editSG = 0;
    cnfEdit = false;
    timestamp = 0;
  }
};

struct SGSpot {
  std::string name;         //定值点名称
  std::string reference;    //唯一路径名
  std::string activeValue;  //激活区数据
  std::string editValue;    //编辑区数据
  MmsType type;             //值类型
  SGSpot() {
    type = MMS_DATA_ACCESS_ERROR;
  }
};

class SettingGroupManager : public IEC61850baseBusiness {
 private:
  /* data */
  bool run;
  std::string SGCBRef;
  std::string deviceName;
  std::shared_ptr<SettingGroupControllor> mSGCB;
  std::list<std::shared_ptr<SGSpot>> SGValues;
  bool hasSettingDataSet;
  std::list<std::shared_ptr<SGSpot>> SETValues;  //参数整定列表

 public:
  SettingGroupManager(std::shared_ptr<IEC61850Model> model);
  ~SettingGroupManager();

  bool readoperate();
  bool start() override;
  bool exit() override;
  bool collect() override;
  bool restart() override;

  //模型解析函数
  bool getSGCBFromModel();
  IedClientError getSGCBFromMmsValue(MmsValue* origin);
  MmsType checkMmsType(MmsValue* value, int index);
  bool mmsValueToString(MmsValue* value, std::string& result);
  //返回一个指向MmsValue的指针，需要使用者主动使用MmsValue_delete释放内存
  MmsValue* stringToMmsValue(const std::string& val, MmsType type);
  //解出返回值按顺序写入定值测点
  IedClientError getSGValuesFromMmsValue(MmsValue* origin, std::list<std::shared_ptr<SGSpot>>& spots, FunctionalConstraint fc);
  // SGSpot转proto的message
  void SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::settingGroupService::SettingGroup_Property* property);
  void SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::settingGroupService::SettingGroupPreset_PropertyValue* property);

  //服务器没有定值数据集，遍历逻辑设备，解析功能约束为SG的DA
  void parseLogicalDevice(const std::string& deviceRef);
  void parseLogicalNode(const std::string& ln);
  void getDataByFC(const std::string& doRef, FunctionalConstraint FC, std::list<std::shared_ptr<SGSpot>>& reslut, int deep, std::string& name);

  //服务器拥有定值数据集，读取数据集构建定值点(弃用)
  IedClientError readSetingDataSetFromLN(const std::string& LNRef);
  IedClientError ParseDataSet(const std::string& dataSetRef);

  // ACSI协议层函数
  IedClientError selectActiveSG(const std::string& SGCBRef, int num);
  IedClientError selectEditSG(const std::string& SGCBRef, int num);
  IedClientError setEditSGValues(const std::string& ref, MmsValue* value);
  IedClientError confirmEditSGValues(const std::string& SGCBRef);
  IedClientError getSGValues(FunctionalConstraint fc);
  IedClientError getSGCBValues(const std::string& SGCBRef, FunctionalConstraint fc);

  IedClientError getMultipleSGValues(FunctionalConstraint fc, std::list<std::shared_ptr<SGSpot>>& spotList);
  IedClientError setMultipleSGValues(std::list<SGSpot>& spots);

  //定值业务接口,被advancedRPC调用
  int ListSettingGroups(std::string& requestJson, std::string& result);
  int GetSettingGroupPreset(std::string& requestJson, std::string& result);
  int BeginUpdateSettingGroupPreset(std::string& requestJson, std::string& result);
  int CommitUpdateSettingGroupPreset(std::string& requestJson, std::string& result);
  int EnableSettingGroupPreset(std::string& requestJson, std::string& result);

  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);
};

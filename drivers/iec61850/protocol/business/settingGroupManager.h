#pragma once

#include <chrono>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "internal/pkg/proto/settingGroup/setting_group.pb.h"
#include "internal/pkg/proto/settingValues/setting.pb.h"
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
using google::protobuf::Timestamp;
using internal::pkg::proto::setting_group::BeginUpdateSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::BeginUpdateSettingGroupPresetResponse;
using internal::pkg::proto::setting_group::CommitUpdateSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::EnableSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::GetEnableSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::GetEnableSettingGroupPresetResponse;
using internal::pkg::proto::setting_group::GetSettingGroupPresetRequest;
using internal::pkg::proto::setting_group::ListSettingGroupsRequest;
using internal::pkg::proto::setting_group::ListSettingGroupsResponse;
using internal::pkg::proto::setting_group::SettingGroup;
using internal::pkg::proto::setting_group::SettingGroup_Property;
using internal::pkg::proto::setting_group::SettingGroupPreset;

using internal::pkg::proto::setting::BatchUpdateSetpointsRequest;
using internal::pkg::proto::setting::BatchUpdateSetpointsResponse;
using internal::pkg::proto::setting::ListSetpointsResponse_Property;
using internal::pkg::proto::setting::ListSetpointsRequest;
using internal::pkg::proto::setting::ListSetpointsResponse;
using internal::pkg::proto::setting::BatchUpdateSetpointsResponse_Result;
using internal::pkg::proto::setting::Setpoint;
using internal::pkg::proto::setting::Status;

/*
选择一个定值组到编辑区后将重置保留时间（当前时间+300秒），在这之后服务器将编辑区号置0，
不再保留编辑区，所以进行读取或者写入等涉及到编辑区的操作前需先选择编辑区。
*/

struct SettingGroupControllor {
  uint8_t actSG;
  uint8_t numOfSGs;
  uint8_t editSG;      // 0 at power-up
  bool cnfEdit;        // 确认编辑，false at power-up
  uint64_t timestamp;  //激活区上一次修改的时间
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
  std::string propertyValue;  //定值点数据，读编辑区还是激活区都存于此
  std::string unit;           //单位
  MmsType type;             //值类型
  SGSpot() {
    type = MMS_DATA_ACCESS_ERROR;
  }
};
// boolean/date/dateTime/float/duration/integer/string/time
enum SGValueType : unsigned int {
  FloatRules = 1,
  DoubleRules = 2,
  Int32Rules = 3,
  Int64Rules = 4,
  UInt32Rules = 5,
  UInt64Rules = 6,
  SInt32Rules = 7,
  SInt64Rules = 8,
  Fixed32Rules = 9,
  Fixed64Rules = 10,
  SFixed32Rules = 11,
  SFixed64Rules = 12,
  BoolRules = 13,
  StringRules = 14,
  BytesRules = 15,
  TimestampRules = 22
};

class SettingGroupManager : public IEC61850baseBusiness {
 private:
  /* data */
  bool run;
  std::string SGCBRef;
  std::list<std::string> deviceNames;
  std::string token;
  std::unique_ptr<SettingGroupControllor> mSGCB;
  std::list<std::shared_ptr<SGSpot>> SGValues;
  std::unordered_map<std::string_view, MmsType> settingGroupRefTOType;  //通过定值的引用找到它的MmsType

  bool hasSettingDataSet;
  std::unordered_map<std::string, std::list<std::shared_ptr<SGSpot>>> SETValues;  //参数整定列表
  std::unordered_map<std::string_view, MmsType> SETValuesRefTOType;

 public:
  SettingGroupManager(std::shared_ptr<IEC61850Model> model);
  ~SettingGroupManager();

  bool readoperate();
  bool start() override;
  bool exit() override;
  bool collect() override;
  bool restart() override;
  bool init();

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
  void SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::setting_group::SettingGroup_Property* property);
  void SGSpotToMessage(const SGSpot& sgSpot, internal::pkg::proto::setting_group::SettingGroupPreset_PropertyValue* property);
  void SGSpotToMessage(const SGSpot& sGSpot, internal::pkg::proto::setting::ListSetpointsResponse_Property* property);
  void SGSpotToMessage(const SGSpot& sGSpot, internal::pkg::proto::setting::Setpoint* property);
  void loadSettingGroupPreset(uint num, internal::pkg::proto::setting_group::SettingGroupPreset* settingGroupPreset);
  void MessageToSGSpot(SGSpot& sgSpot, const internal::pkg::proto::setting_group::SettingGroupPreset_PropertyValue* property);
  void MessageToSGSpot(SGSpot& sgSpot, const internal::pkg::proto::setting::Setpoint* property);

  //服务器没有定值数据集，遍历逻辑设备，解析功能约束为SG的DA
  void parseLogicalDevice(const std::string& deviceRef);
  void parseLogicalNode(const std::string& ln);
  void getDataByFC(const std::string& doRef, FunctionalConstraint FC, std::list<std::shared_ptr<SGSpot>>& reslut, int deep, std::string& name, std::string& unitName);

  //服务器拥有定值数据集，读取数据集构建定值点(弃用)
  IedClientError readSetingDataSetFromLN(const std::string& LNRef);
  IedClientError ParseDataSet(const std::string& dataSetRef);

  // ACSI协议层函数
  IedClientError selectActiveSG(const std::string& SGCBRef, int num);
  IedClientError selectEditSG(const std::string& SGCBRef, int num);
  IedClientError setEditSGValues(const std::string& ref, MmsValue* value, FunctionalConstraint fc);
  IedClientError confirmEditSGValues(const std::string& SGCBRef);
  IedClientError getSGValues(FunctionalConstraint fc);
  IedClientError getSGCBValues(const std::string& SGCBRef, FunctionalConstraint fc);

  IedClientError getMultipleSGValues(FunctionalConstraint fc, std::list<std::shared_ptr<SGSpot>>& spotList);
  IedClientError setMultipleSGValues(FunctionalConstraint fc, std::list<SGSpot>& spots, std::list<bool>& result);

  //定值业务接口,被advancedRPC调用
  int ListSettingGroups(const std::string& requestJson, std::string& result);
  int GetSettingGroupPreset(const std::string& requestJson, std::string& result);
  int GetEnableSettingGroupPreset(const std::string& requestJson, std::string& result);
  int BeginUpdateSettingGroupPreset(const std::string& requestJson, std::string& result);
  int CommitUpdateSettingGroupPreset(const std::string& requestJson, std::string& result);
  int EnableSettingGroupPreset(const std::string& requestJson, std::string& result);

  //参数设置业务接口，被advancedRPC调用
  int ListSettingValues(const std::string& requestJson, std::string& result);
  int UpdateSettingValues(const std::string& requestJson, std::string& result);

  static void createToken(int length, std::string& result);
  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);
};
std::string getUnit(int unitCode);
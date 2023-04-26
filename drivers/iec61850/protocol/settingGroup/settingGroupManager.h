#pragma once;

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../iec61850Interface.h"
#include "../iec61850basebusiness.h"
#include "board.h"
// #include "iec61850SGControllor.h"
#include "libiec61850/iec61850_client.h"
#include "libiec61850/iec61850_model.h"
#include "libiec61850/mms_value.h"
class IEC61850Agent;
class IEC61850Board;
class IEC61850Model;
/*
选择一个定值组到编辑区后将重置保留时间（当前时间+300秒），在这之后服务器将编辑区号置0，
不再保留编辑区，所以进行读取或者写入等涉及到编辑区的操作前需先选择编辑区。

*/

struct SettingGroup {
  uint8_t actSG;
  uint8_t numOfSGs;
  uint8_t editSG; /* 0 at power-up */
  bool cnfEdit;   /* 确认编辑，false at power-up */
  uint64_t timestamp;
  SettingGroup() {
    actSG = 0;
    numOfSGs = 0;
    editSG = 0;
    cnfEdit = false;
    timestamp = 0;
  }
};

struct SGSpot {
  std::string id;           //唯一标识
  std::string reference;    //唯一路径名
  std::string activeValue;  //激活区数据
  std::string editValue;    //编辑区数据
  MmsType type;             //值类型
  static int spotNum;       //值序号
  SGSpot() { spotNum++; }
};

class SettingGroupManager : public IEC61850baseBusiness {
 private:
  /* data */
  bool run;
  std::string SGCBRef;
  std::string deviceName;
  std::shared_ptr<SettingGroup> mSGCB;
  std::list<std::shared_ptr<SGSpot>> SGValues;
  bool hasSettingDataSet;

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
  bool checkMmsType(MmsValue* value, int index, MmsType type);

  //服务器没有定值数据集，遍历逻辑设备，解析功能约束为SG的DA

  void parseLogicalDevice(const std::string& deviceRef);
  void parseLogicalNode(const std::string& ln);
  void getDataByFC(const std::string& doRef, FunctionalConstraint FC, int deep);

  //服务器拥有定值数据集，读取数据集构建定值点
  IedClientError readSetingDataSetFromLN(const std::string& LNRef);
  IedClientError ParseDataSet(const std::string& dataSetRef);

  //定值协议接口
  IedClientError selectActiveSG(const std::string& SGCBRef, int num);
  IedClientError selectEditSG(const std::string& SGCBRef, int num);
  IedClientError setEditSGValues(const std::string& ref, MmsValue* value);
  IedClientError confirmEditSGValues(const std::string& SGCBRef);
  IedClientError getSGValues(FunctionalConstraint fc);
  IedClientError getSGCBValues(const std::string& SGCBRef, FunctionalConstraint fc);

  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);
};

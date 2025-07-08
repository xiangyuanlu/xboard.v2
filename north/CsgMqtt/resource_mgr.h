#pragma once

#include <iostream>
#include <mutex>
#include <unordered_map>

#include "kuaiMqtt_def/kuaiMqtt_conf.h"
#include "pkg/boarddef/spot_value.h"
#include "pkg/shared_resource/shr_center.h"
namespace xbrother {
namespace xboard {
class ResourceMgr : public resource::IResourceSubscriber {
 public:
  ResourceMgr();
  ~ResourceMgr();
  bool Init(std::shared_ptr<KuaiMqttOption> option);

  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids);
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources);
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs);

  //解析配置表
  bool ParseResource(const nlohmann::json& resJson);
  void AddNewDevice(const nlohmann::json& resJson);
  void UpdateResouce(const nlohmann::json& resources, std::set<std::string>& deviceTypes);
  void CreatResource();

  //数据更新,推送间隔和数据变化更新（废弃）
  std::pair<std::string, std::string> ProcessSpotValue(const std::shared_ptr<SpotValue>& boardInfo,
                                                       const std::shared_ptr<std::vector<SpotValue>>& spotValues, std::vector<std::string>& alarmJsonStrs);
  //数据更新，只更新快照
  std::pair<std::string, std::string> UpdateSpotValue(const std::shared_ptr<SpotValue>& boardInfo,
                                                      const std::shared_ptr<std::vector<SpotValue>>& spotValues, std::vector<std::string>& alarmJsonStrs);

  //获取单个设备的测点
  std::pair<std::string, std::string> GetDeviceData(const std::string& boardID);

  //获取快照的所有设备id
  std::vector<std::string> GetBoards();

  //获取相关属性
  std::string GetFilePath();
  std::string GetTemFilePath();
  void MoveTemFilePath();
  bool CheckTemFile();
  void CleanTemFile();
  //根据rid获取设备实时数据topic
  std::string GetDeviceDataTopicByRid(const std::string& resourceID);
  //获取采集器配置信息topic
  std::string GetAU02InfoTopic();
  //获取采集器告警topic
  std::string GetAlarmTopic();

  //日志打印topic
  void PrintTopic();

  //创建采集器配置信息报文段
  std::string CreatAU02InfoData();

  //创建告警心跳包
  std::string CreatAlarmkeepAlive();

  //获取采集器sn码
  std::string GetSNcode();

  //根据测点信息数组构建告警规则
  std::vector<AlarmRule> CreatAlarmRuleFromSpotInfo(const std::vector<std::string>& spotInfo);
  //返回告警事件，这个应该是测点的成员函数
  std::vector<ThirdEvent> CheckAlarm(std::shared_ptr<ThirdSpotValue> spotValue);

  //获取推送间隔
  int GetPushInterval();

  bool isReg;  //是否已经注册

 private:
  int pushInterval;      //推送间隔
  std::string sncode;    // sn码
  std::string area;      //区域
  std::string building;  //楼栋
  std::string au02id;    //采集器编码
  std::string roomName;  //房间号码

  std::mutex resourceMutex;                                                                       //配置资源锁
  std::mutex resourceFileMutex;                                                                   //配置文件访问锁
  std::string resourceFilePath;                                                                   //配置表路径
  std::string temFilePath;                                                                        //临时文件路径
  std::unordered_map<std::string, std::shared_ptr<ThirdSpotValue>> ridThirdSpot;                  //维护更新的测点表
  std::unordered_map<std::string, std::vector<std::shared_ptr<ThirdSpotValue>>> devRidThirdSpot;  //设备ID及其对应第三方测点
  std::unordered_map<std::string, std::shared_ptr<ThirdDevice>> ridThirdDevice;                   //设备表
  std::unordered_map<std::string, uint64_t> timestampMap;                                         //设备上次推送时间
};

}  // namespace xboard
}  // namespace xbrother
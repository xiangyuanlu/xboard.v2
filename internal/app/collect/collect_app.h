#pragma once

#include <atomic>
#include <memory>
#include <string>
#ifndef LIBGO
#include <list>
#endif

#include <thread>

#include "internal/app/app.h"
#include "internal/app/collect/agent_impl.h"
#include "internal/app/collect/agent_plugin_manager.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/broker/broker.h"
#include "internal/pkg/config/collectconf.h"
#include "internal/pkg/sync/sync_client.h"
#include "internal/pkg/proto/collect/collect.pb.h"
#include "internal/pkg/proto/settingGroup/setting_group.pb.h"
#include "internal/pkg/proto/settingValues/setting.pb.h"
#include "internal/pkg/proto/substitute/substitute.pb.h"
#include "pkg/boarddef/substitute.h"
#include "pkg/cmdbapi/resource.h"
#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

using google::protobuf::Empty;
using google::protobuf::stringpiece_internal::StringPiece;
using google::protobuf::util::JsonStringToMessage;
using google::protobuf::util::MessageToJsonString;

using internal::pkg::proto::collect::BoardList;
using internal::pkg::proto::collect::GetBoardCommunicationResp;
using internal::pkg::proto::collect::GetConfigUiReq;
using internal::pkg::proto::collect::GetConfigUiResp;
using internal::pkg::proto::collect::GetDebugResp;
using internal::pkg::proto::collect::GetDriverDebugResp;
using internal::pkg::proto::collect::GetSpotResp;
using internal::pkg::proto::collect::GetStatusResp;
using internal::pkg::proto::collect::GetTaskCommandResp;
using internal::pkg::proto::collect::GetTaskExportReq;
using internal::pkg::proto::collect::GetTaskExportResp;
using internal::pkg::proto::collect::GetValueKEResp;
using internal::pkg::proto::collect::GetValueResp;
using internal::pkg::proto::collect::PostDriverDebugReq;
using internal::pkg::proto::collect::PostDriverSettingReq;
using internal::pkg::proto::collect::PostDriverSettingResp;
using internal::pkg::proto::collect::PostStatusReq;
using internal::pkg::proto::collect::PostValueKEResp;
using internal::pkg::proto::collect::PostValueReq;
using internal::pkg::proto::collect::PostValueResp;
using internal::pkg::proto::collect::PostValueToWebResp;
using internal::pkg::proto::collect::ResourceDebugID;
using internal::pkg::proto::collect::SynPostDeviceResp;
using internal::pkg::proto::collect::TaskInfo;
using internal::pkg::proto::collect::TestResp;
using internal::pkg::proto::collect::VirtualReq;
using internal::pkg::proto::common::CommonMsg;
using internal::pkg::proto::common::CommonMsg2;

using internal::pkg::proto::common::PostControlReq;
using internal::pkg::proto::common::PullValueResp;
using internal::pkg::proto::common::PushValueReq;
using internal::pkg::proto::common::ResourceID;
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::common::TemplateIDs;
using internal::pkg::proto::common::UpdateProtocolsReq;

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
using internal::pkg::proto::setting_group::SettingGroupPreset;

using internal::pkg::proto::setting::BatchUpdateSetpointsRequest;
using internal::pkg::proto::setting::BatchUpdateSetpointsResponse;
using internal::pkg::proto::setting::ListSetpointsRequest;
using internal::pkg::proto::setting::ListSetpointsResponse;

using internal::pkg::proto::substitute::BatchDisableSubstitutesRequest;
using internal::pkg::proto::substitute::BatchEnableSubstitutesRequest;
using internal::pkg::proto::substitute::BatchUpdateSubstitutesRequest;
using internal::pkg::proto::substitute::BatchUpdateSubstitutesResponse;

namespace xbrother {
namespace xboard {

enum DeviceChangeTaskType { DEVICE_UPDATE, DEVICE_DEL };

class CollectApp : public IApp, public ISouthPlatform {
 public:
  CollectApp();

  ~CollectApp() override;

  static CollectApp* GetInstance();

  int Init(IAppContext* cfg) override;

  int Start() override;

  int Stop() override;

  std::string GetName() override;

  std::string GetVersion() override;

  int PushValue(const SpotValue& bv, const std::vector<SpotValue>& svs) override;

  int PullValue(const std::vector<std::string>& ids, std::vector<SpotValue>& svs) override;

  int Control(const std::string& spot_id, const std::string& value) override;

  IBlobPusher* BlobPusherCreate() override;
  int BlobPusherDestory(IBlobPusher* blobPusher) override;
  int GetCollectConfig(std::unordered_map<std::string, std::string>& config) override;
  int AdvanceRPCSouth(const std::string& requestJsonStr, std::string& response) override;
  int AdvanceRPCNorth(const std::string& requestJsonStr, std::string& response) override;

  int SetSpotStatus(const std::string& spotId, const XbrotherStatus& status);
  int GetSpotStatus(const std::string& spotId, XbrotherStatus& status);
  int RemoveStatus(const std::string& spotId);

 public:
  //采集服务接口实现
  int GetTest(const ResourceID* request, TestResp* response);
  int GetValue(const ResourceID* request, GetValueResp* response);
  int GetValueKE(const ResourceID* request, GetValueKEResp* response);
  int GetDebug(const ResourceDebugID* request, CommonMsg* response);
  int GetSpot(const ResourceID* request, GetSpotResp* response);
  int GetStatus(const ResourceIDs* request, GetStatusResp* response);
  int GetCommunication(const ResourceIDs* request,
                       GetBoardCommunicationResp* response);
  int DelDevice(const ResourceIDs* request, Empty* response);
  int GetTask(const ResourceID* request, CommonMsg* response);
  int GetTaskCommand(const ResourceID* request, CommonMsg* response);
  int PostValue(const PostValueReq* request, PostValueToWebResp* response);

  int PostValueKE(const PostValueReq* request, PostValueKEResp* response);
  int PostStatus(const PostStatusReq* request, Empty* response);
  int PostControl(const PostControlReq* request, Empty* response);
  int PostDevice(const ResourceIDs* request, Empty* response);
  int SynPostDevice(const BoardList* request, CommonMsg2* response);
  int PostTask(const TaskInfo* request, Empty* response);
  int PostDriverSetting(const PostDriverSettingReq* request, CommonMsg* response);
  int PostDriverDebug(const PostDriverDebugReq* request, CommonMsg* response);
  int GetDriverDebug(const ResourceDebugID* request, CommonMsg* response);

  // int PostDevicePrivate(const PostDevicePrivateReq* request, CommonMsg* response);

  int PostUpdateTemplate(const TemplateIDs* request, Empty* response);
  int PostUpdateProtocols(const UpdateProtocolsReq* request, Empty* response);
  int GetConfigUI(const GetConfigUiReq* request, GetConfigUiResp* response);

  int PushValue(const PushValueReq* request, Empty* response);
  int PullValue(const ResourceIDs* request, PullValueResp* response);
  int VirtualOperate(const VirtualReq* request, CommonMsg* response);

  int PostConfigUI(const Empty* request, CommonMsg* response);

  //定值服务接口实现
  int ListSettingGroups(const ListSettingGroupsRequest* request, ListSettingGroupsResponse* response);
  int GetSettingGroupPreset(const GetSettingGroupPresetRequest* request, SettingGroupPreset* response);
  int GetEnableSettingGroupPreset(const GetEnableSettingGroupPresetRequest* request,
                                  GetEnableSettingGroupPresetResponse* response);
  int BeginUpdateSettingGroupPreset(const BeginUpdateSettingGroupPresetRequest* request,
                                    BeginUpdateSettingGroupPresetResponse* response);
  int CommitUpdateSettingGroupPreset(const CommitUpdateSettingGroupPresetRequest* request, Empty* response);
  int EnableSettingGroupPreset(const EnableSettingGroupPresetRequest* request, Empty* response);

  //参数设置接口实现
  int ListSetPoints(const ListSetpointsRequest* request, ListSetpointsResponse* response);
  int BatchUpdateSetPoints(const BatchUpdateSetpointsRequest* request, BatchUpdateSetpointsResponse* response);

  // prometheus
  int GetMetrics(const Empty* request, std::string& response);
  //取代
  int PostUpdateSubtitute(const BatchUpdateSubstitutesRequest* request, CommonMsg* response);
  int PostEnableSubtitute(const BatchEnableSubstitutesRequest* request, CommonMsg* response);
  int PostDisableSubtitute(const BatchDisableSubstitutesRequest* request, CommonMsg* response);

 private:
  //添加设备的具体实现
  int addBoard(const std::shared_ptr<resource::IBoardItem>& board);
  int initAddBoard(const std::shared_ptr<resource::IBoardItem>& board);
  int startCollectAfterInit();

  //更新设备的具体实现
  int updateBoard(const std::string& resID, std::shared_ptr<Agent> agent = nullptr);
  int synUpdateBoard(const std::shared_ptr<resource::IBoardItem>& bi);
  //删除设备的具体实现
  int deleteBoard(const std::string& resID);

  //从IBoardItem构建出完整的Agent内部结构BoardInfo，并返回采集代理名
  int constructBoardInfo(const std::shared_ptr<resource::IBoardItem>& boardIn, BoardInfo& boardOut, AgentConf*& conf);

  //返回已创建的采集代理或者创建采集代理
  std::shared_ptr<Agent> createAgent(const std::string& agentName, bool& newFlag);

  //初始化采集代理
  int initAgent(const std::shared_ptr<Agent>& agent, const AgentConf* conf);

  //根据测点ID定位采集代理
  std::shared_ptr<Agent> findAgentByResourceID(const std::string& resourceID);

  //根据Agent定位采集代理名
  std::string findNameByAgent(const std::shared_ptr<Agent>& agent);

  //按Agent对测点ID分组
  int groupResourceIDsByAgent(const std::vector<std::string>& ids,
                              std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>>& agentToResIDs);

  //添加board操作任务队列
  int addTask(std::string resId, DeviceChangeTaskType taskType);
  int addUpdateFailToTask(std::string resId);

  bool checkSpotValueIsSend(const SpotValue& sv, bool isBoard = false);

  int delBoardSpotValues(std::string resourceID);

  //取代
  void initSubstituteConfig();
  bool isSubstituted(const SpotValue& sv);
  bool substitute(SpotValue& sv);

  // 初始化加载抓包配置
  void initCapCmdConfig();
  bool SaveCapCmdConfig(const TaskInfo* request);
  void SetCapParamFromHttp(std::string& params, const TaskInfo* request);
  void SetCapParamFromLoad(std::string& params, const std::shared_ptr<CapCmdConfig>& cfg);
  // 根据抓包配置参数决定启动抓包
  void InvokeCapture();
  // int getSpotValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values);

 private:
  static CollectApp* g_pCollectApp;
  AppManager* appmgr_;                //采集服务单例
  std::atomic<bool> isStarted;        //服务启动标志
  std::shared_ptr<CollectConf> cfg_;  //服务配置
  bool isV3_;                         // KE版本号
  bool hasEventModule;
  std::atomic_bool isReadyCollect_;

  std::shared_ptr<AgentPluginManager> pluginMgr_;                                   //采集插件管理器
  std::unordered_map<std::string, std::shared_ptr<Agent>> nameToAgent_;             //代理名与代理映射
  std::unordered_map<std::shared_ptr<Agent>, std::string> agentToName_;             //代理与代理名映射
  std::map<std::string, std::shared_ptr<Agent>> resToAgent_;  //设备与代理映射
  std::unordered_map<std::string, std::shared_ptr<SpotValue>> snapshotSpotValues_;  //测点resource_id缓存快照
  std::unordered_map<std::string, std::unordered_set<std::string>> devToSpots_;     //设备与测点映射
  std::unordered_map<std::string, XbrotherStatus> m_mapSpotStatus;  //测点状态，主要存储告警类型。
  std::unordered_map<std::string, std::shared_ptr<SubstituteConfig>> spotToSubstitute_;  //测点与取代配置映射
  std::unordered_map<std::string, std::string> standIdToResourceId_;  //测点stand_id,resource_id配置映射
  std::unordered_map<std::string, std::shared_ptr<CapCmdConfig>> capCmdConfig_;  //抓取命令配置
  std::unordered_map<std::string, int16_t> boardPusNum_;  //board----pushnum

 private:
#ifdef LIBGO
  co_mutex nameToAgentLock_,
      resToAgentLock_;                                     //两个映射互斥锁
  std::shared_ptr<co_chan<std::string>> updateFailQueue_;  //设备更新失败队列
#else

  std::mutex nameToAgentLock_,
      resToAgentLock_;                                                                        //两个映射互斥锁
  std::shared_ptr<std::list<std::pair<std::string, DeviceChangeTaskType>>> updateFailQueue_;  //设备更新队列
  std::mutex updateFailQueueLock_;                                                            //失败队列互斥锁
  std::mutex devToSpotsLock_;
  std::mutex snapshotLock_;
  std::mutex spotToSubstituteLock_;

#endif
  std::thread collect_main_thread_;               //采集服务主线程
  std::atomic<bool> collect_main_thread_status_;  //采集服务主线程状态
  IBroker* processApp_;                           //下游的处理器
  std::atomic<int> debugMetricCount;
  std::atomic<bool> getAllBoards_;
  std::atomic<bool> getBoardsUpdateTemplate_;
  std::shared_ptr<xbrother::SyncClient> syncClient_;  //HA主备同步客户端
};

#ifdef __cplusplus
extern "C" {
#endif
IApp* CreateApp();
#ifdef __cplusplus
}
#endif

}  // namespace xboard
}  // namespace xbrother

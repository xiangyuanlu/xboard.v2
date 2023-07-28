#pragma once

#include <shared_mutex>

#include "internal/app/app.h"
#include "internal/app/event/event_app.h"
#include "internal/app/north/north_impl.h"
#include "internal/app/north/north_plugin_manager.h"
#include "internal/pkg/broker/broker.h"
#include "internal/pkg/config/northconf.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/tsdb/tsdb.h"
#include "pkg/boarddef/platform.h"

using google::protobuf::Empty;
using internal::pkg::proto::common::CommonMsg;
using internal::pkg::proto::common::CommonReqMsg;
using internal::pkg::proto::common::DebugParams;
using internal::pkg::proto::common::PostControlReq;
using internal::pkg::proto::common::ProgressMsg;
using internal::pkg::proto::common::PullValueResp;
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::north::GetHistoryValueReq;
using internal::pkg::proto::north::GetHistoryValueResp;
using internal::pkg::proto::north::PostXnorthStatusReq;
using internal::pkg::proto::north::XnorthConfig;
using internal::pkg::proto::north::XnorthConfigList;
using internal::pkg::proto::north::XnorthID;
using internal::pkg::proto::north::XnorthName;
using internal::pkg::proto::north::XnorthOption;
using internal::pkg::proto::north::XnorthStatus;

namespace xbrother {
namespace xboard {

class NorthApp : public IApp, public INorthPlatform {
 public:
  NorthApp();

  ~NorthApp() override;

  static NorthApp* GetInstance();

  int Init(IAppContext* cfg) override;

  int Start() override;

  int Stop() override;

  std::string GetName() override;

  std::string GetVersion() override;

  int SubscribeValue(std::shared_ptr<IQueue>& queue) override;
  int SubscribeValues(std::vector<std::shared_ptr<IQueue>>& queueVec) override;
  void UnSubscribeValue(const std::shared_ptr<IQueue>& queue) override;

  int SubscribeEvent(std::shared_ptr<IQueue>& queue) override;

  void UnSubscribeEvent(const std::shared_ptr<IQueue>& queue) override;

  int GetSnapValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values) override;

  int GetHistoryValue(std::vector<std::string>& ids, uint64_t begin, uint64_t end,
                      std::unordered_map<std::string, std::vector<SpotValue>>& res2values) override;

  int Control(const std::string& spot_id, const std::string& value) override;

  int EventConfir(const std::string& eventID, const string& type) override;

  IBlobPusher* BlobPusherCreate() override;
  int BlobPusherDestory(IBlobPusher* bp) override;
  int AdvanceRPCSouth(const std::string& requestJsonStr, std::string& response) override;
  int AdvanceRPCNorth(const std::string& requestJsonStr, std::string& response) override;

  int Open(BlobInfo& info);
  int Write(BlobInfo& info, void* buf, int len);
  int Close(BlobInfo& info);

 public:
  // RPC接口
  int GetXnorthList(const XnorthName* request, XnorthConfigList* response);
  int PostXnorth(const XnorthConfig* request, XnorthConfig* response);
  int DelXnorth(const XnorthConfig* request, Empty* response);

  int GetXnorthInfo(const XnorthConfig* request, XnorthConfig* response);
  int GetXnorthStatus(const XnorthConfig* request,
                      XnorthStatus* response);  // 获取当前连接状态
  int PostXnorthRefresh(const XnorthID* request, Empty* response);
  int PostXnorthUpdate(const XnorthConfig* request, Empty* response);

  int PostXnorthStatus(const PostXnorthStatusReq* request,
                       Empty* response);  // 设置北向启停状态
  int GetSnapValue(const ResourceIDs* request, PullValueResp* response);
  int GetHistoryValue(const GetHistoryValueReq* request, GetHistoryValueResp* response);
  int Control(const PostControlReq* request, Empty* response);

  int GetProgressMsg(const CommonReqMsg* request, ProgressMsg* response);

  int FileService(const CommonReqMsg* request, CommonMsg* response);

  int DebugPrint(const DebugParams* request, Empty* response);

  int AdvancedRPC(const CommonReqMsg* request, CommonMsg* response);

 private:
  //创建所有的北向代理
  int createNorths();

  //释放所有的北向代理
  int destroyNorths();

  //初始化北向代理,如果northor为空，同时创建
  int initNorth(std::shared_ptr<Northor>& northor, const NorthorConf* conf);

  //根据北向代理名定位北向代理
  std::shared_ptr<Northor> findNorthByName(const std::string& northName);

  //根据北向名称找到所有北向
  std::list<XnorthOption> getNorthOptionsByNorthName(const std::string& northName);

  //根据北向代理名设置北向代理
  void setNorthByName(const std::string& northName, const std::shared_ptr<Northor>& northor);
  //调用拓展接口(允许先初始化北向)
  int advancedRPC(const CommonReqMsg* request, std::string& northorName, std::string& result);

 private:
  static NorthApp* g_pNorthApp;                                            //北向服务单例
  std::atomic<bool> isStarted;                                             //服务启动标志
  std::shared_ptr<NorthConf> cfg_;                                         //服务配置
  std::shared_ptr<NorthPluginManager> pluginMgr_;                          //北向插件管理器
  std::unordered_map<std::string, std::shared_ptr<Northor>> nameToNorth_;  //北向代理名与北向映射
  std::shared_mutex nameToNorthLock_;                                      //映射互斥锁
  IBroker* processApp_;                                                    //上游的数据处理服务
  ISouthPlatform* collectApp_;                                             //上游的采集业务
  ITsdb* tsdbApp_;                                                         //同级的时序存储服务
  EventApp* m_eventApp;                                                    //告警App
  std::atomic<int> valueQueueCount_;                                       //订阅测点队列总数
  std::atomic<int> eventQueueCount_;                                       //订阅事件队列总数

  std::unordered_map<std::string, XnorthOption> idToNorthOption_;  //北向id与北向配置信息
  std::shared_mutex idToOptionLock_;                               //映射互斥锁

  std::list<IBlobPusher*> listBlobPusher_;  //北向推送录播文件
  std::shared_mutex blobPusherLock_;        //对于互斥锁

  // northorName-北向脏位，标志某个北向是否需要检查更新option
  std::unordered_map<std::string, bool> northorDirty_;
  std::shared_mutex northorDirtyLock_;  //北向脏位锁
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

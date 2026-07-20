#pragma once

#include <prometheus/registry.h>

#include <atomic>
#include <mutex>
#include <unordered_map>

#include "internal/app/app.h"
#include "internal/app/collect/collect_app.h"
#include "internal/app/event/event_app.h"
#include "internal/app/north/north_app.h"
#include "internal/app/strategy/strategy_app.h"
#include "internal/app/tsdb/tsdb_app.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/config/apiconf.h"
#if defined(ARCH_ARMV5)
#include "pkg/shared_resource/resource_publisher.h"
#endif
#include "third_party/handy/handy/handy.h"

namespace xbrother {
namespace xboard {
class ApiApp : public IApp {
 public:
  ApiApp();

  ~ApiApp() override;

  static ApiApp *GetInstance();

  int Init(IAppContext *context) override;

  int Start() override;

  int Stop() override;

  std::string GetName() override;

  std::string GetVersion() override;

 public:
  //采集服务接口
  void GetTest(const handy::HttpConnPtr &conn);
  void GetValue(const handy::HttpConnPtr &conn);
  void GetValueKE(const handy::HttpConnPtr &conn);
  void GetDebug(const handy::HttpConnPtr &conn);
  void GetSpot(const handy::HttpConnPtr &conn);
  void GetStatus(const handy::HttpConnPtr &conn);
  void GetCommunication(const handy::HttpConnPtr &conn);
  void DelDevice(const handy::HttpConnPtr &conn);
  void GetTask(const handy::HttpConnPtr &conn);
  void GetTaskExport(const handy::HttpConnPtr &conn);
  void GetTaskCommand(const handy::HttpConnPtr &conn);
  void PostValue(const handy::HttpConnPtr &conn);
  void PostValueKE(const handy::HttpConnPtr &conn);
  void PostStatus(const handy::HttpConnPtr &conn);
  void PostControl(const handy::HttpConnPtr &conn);
  void PostDevice(const handy::HttpConnPtr &conn);
  void SynPostDevice(const handy::HttpConnPtr &conn);
  void PostTask(const handy::HttpConnPtr &conn);
  void PostDriverSetting(const handy::HttpConnPtr &conn);
  void PostDriverDebug(const handy::HttpConnPtr &conn);
  void GetDriverDebug(const handy::HttpConnPtr &conn);
  void PostDevicePrivate(const handy::HttpConnPtr &conn);
  void PostUpdateTemplate(const handy::HttpConnPtr &conn);
  void GetConfigUI(const handy::HttpConnPtr &conn);
  void GetLocalStorage(const handy::HttpConnPtr &conn);
#if defined(ARCH_ARMV5)
  // cmdb资源
  void PostResource(const handy::HttpConnPtr &conn);
#endif

  //定值服务接口
  void ListSettingGroups(const handy::HttpConnPtr &conn);
  void GetSettingGroupPreset(const handy::HttpConnPtr &conn);
  void GetEnableSettingGroupPreset(const handy::HttpConnPtr &conn);
  void BeginUpdateSettingGroupPreset(const handy::HttpConnPtr &conn);
  void CommitUpdateSettingGroupPreset(const handy::HttpConnPtr &conn);
  void EnableSettingGroupPreset(const handy::HttpConnPtr &conn);
  //参数设置接口
  void ListSetPoints(const handy::HttpConnPtr &conn);
  void BatchUpdateSetPoints(const handy::HttpConnPtr &conn);

  //北向服务接口
  void GetXnorthList(const handy::HttpConnPtr &conn);
  void PostXnorth(const handy::HttpConnPtr &conn);
  void GetXnorthProgress(const handy::HttpConnPtr &conn);
  void GetXnorthInfo(const handy::HttpConnPtr &conn);
  void GetXnorthStatus(const handy::HttpConnPtr &conn);
  void PostXnorthRefresh(const handy::HttpConnPtr &conn);
  void DeleteXnorth(const handy::HttpConnPtr &conn);
  void PostXnorthUpdate(const handy::HttpConnPtr &conn);
  void PostXnorthStatus(const handy::HttpConnPtr &conn);
  void XnorthAdvanced(const handy::HttpConnPtr &conn);

  //策略服务接口
  void GetStrategyList(const handy::HttpConnPtr &conn);
  void GetStrategyContent(const handy::HttpConnPtr &conn);
  void PostStrategyContent(const handy::HttpConnPtr &conn);
  void DelStrategy(const handy::HttpConnPtr &conn);
  void PostStrategyStatus(const handy::HttpConnPtr &conn);
  void PostStrategyRun(const handy::HttpConnPtr &conn);

  // TSDB服务接口
  void GetHistoryData(const handy::HttpConnPtr &conn);
  void GetTsdbConfig(const handy::HttpConnPtr &conn);
  void PostTsdbConfig(const handy::HttpConnPtr &conn);
  // monit检活接口
  void GetKeepAlive(const handy::HttpConnPtr &conn);
  // //各项参数指标输出接口
  void GetMetrics(const handy::HttpConnPtr &conn);
  // 日志输出接口
  void GetDebugPrint(const handy::HttpConnPtr &conn);

  //告警服务接口
  void PostEventInfo(const handy::HttpConnPtr &conn);
  void PostEventConfirm(const handy::HttpConnPtr &conn);
  void PostUpdateRuleFile(const handy::HttpConnPtr &conn);
  void GetRuleFile(const handy::HttpConnPtr &conn);
  void GetAlarmType(const handy::HttpConnPtr &conn);
  void GetAlarmLevel(const handy::HttpConnPtr &conn);
  void PostEventExport(const handy::HttpConnPtr &conn);
  void PostAlarmRule(const handy::HttpConnPtr &conn);
  void GetRuleSchema(const handy::HttpConnPtr &conn);
  void PostRuleSchema(const handy::HttpConnPtr &conn);
  void PostCompressRule(const handy::HttpConnPtr &conn);

  //文件服务
  void FileImport(const handy::HttpConnPtr &conn);
  void FileExport(const handy::HttpConnPtr &conn);
  void FileExportProgress(const handy::HttpConnPtr &conn);
  void GetCommunicationErrorLog(const handy::HttpConnPtr &conn);

  //取代功能接口
  void PostUpdateSubtitute(const handy::HttpConnPtr &conn);
  void PostEnableSubtitute(const handy::HttpConnPtr &conn);
  void PostDisableSubtitute(const handy::HttpConnPtr &conn);

  // HA主备同步接口
  void PostSyncSpots(const handy::HttpConnPtr &conn);
  void GetSyncLatestTimestamp(const handy::HttpConnPtr &conn);
  void GetHaCurrentMode(const handy::HttpConnPtr &conn);
  void PostHaSwitchMode(const handy::HttpConnPtr &conn);

  //系统接口
  void PostSystemExit(const handy::HttpConnPtr &conn);

 private:
  static ApiApp *g_pApiApp;  // API服务单例
  AppManager *appmgr;        //服务总管
  std::string logPath_;      // 日志路径
  std::string tfMountPath_;  // tf 卡挂载路径
  std::mutex task_mutex_;
#if defined(ARCH_ARMV5)
  resource::ResourcePublisher resourcePublisher;  // cmdb资源事件发布者
#endif
  std::atomic<bool> isStarted;                     // api启动标志
  std::shared_ptr<ApiConf> cfg_;                   // api配置
  std::unique_ptr<handy::MultiBase> api_base_;     // api事件管理器
  std::unique_ptr<handy::HttpServer> api_server_;  // api服务实例
  std::thread api_main_thread_;                    // api服务主线程

  // HA同步补全状态：key=resource_id, value={last_value, last_timestamp}
  std::unordered_map<std::string, std::pair<std::string, uint64_t>> lastSyncState_;
  std::mutex lastSyncStateLock_;
  std::atomic<uint64_t> latestReceivedTs_{0};  // 备机收到的最新同步时间戳
                                                   //=================================================================
  // std::shared_ptr<prometheus::Registry> registry_;  //参数指标注册器
  // std::unordered_map<std::string, std::shared_ptr<prometheus::Counter>> counter_map_;
  //=================================================================
 private:
  CollectApp *getCollectApp();    //获取采集应用
  NorthApp *getNorthApp();        //获取北向应用
  StrategyApp *getStrategyApp();  //获取策略应用
  TsdbApp *getTsdbApp();          //获取TSDB应用
  EventApp *getEventApp();        //获取告警应用

 private:
  void sendOK(const handy::HttpConnPtr &conn, const std::string &resp_data);
  void sendOK2(const handy::HttpConnPtr &conn, const std::string &resp_data);
  void sendOK3(const handy::HttpConnPtr &conn, const std::string &resp_data);
  void sendOK4(const handy::HttpConnPtr &conn, const std::string &resp_data);
  void sendERROR(const handy::HttpConnPtr &conn, int ret, const std::string &err_msg);
  void sendERROR1(const handy::HttpConnPtr &conn, int ret, const std::string &err_msg);
  void sendERROR2(const handy::HttpConnPtr &conn, const std::string &resp_data, int ret, const std::string &err_msg);
};

#ifdef __cplusplus
extern "C" {
#endif
IApp *CreateApp();
#ifdef __cplusplus
}
#endif

}  // namespace xboard
}  // namespace xbrother

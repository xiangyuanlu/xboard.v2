#pragma once

#include <atomic>
#include <memory>
#include <nlohmann/json.hpp>
#include <queue>
#include <set>
#include <shared_mutex>
#include <thread>

#include "internal/app/app.h"
#include "internal/app/collect/collect_app.h"
#include "internal/app/event/db/rule_option_db.h"
#include "internal/app/event/event_struct.h"
#include "internal/app/event/mq/event_queue.h"
#include "internal/app/event/output/output.h"
#include "internal/app/event/processors/processor.h"
#include "internal/app/event/spot_manager/resource_manager.h"
#include "internal/pkg/broker/broker.h"
#include "internal/pkg/config/eventconf.h"
#include "internal/pkg/proto/event/event.pb.h"
#include "pkg/util/timer/timer.h"

using google::protobuf::Empty;
using internal::pkg::proto::event::AlarmLevelResp;
using internal::pkg::proto::event::AlarmRuleReq;
using internal::pkg::proto::event::AlarmRuleResp;
using internal::pkg::proto::event::AlarmTypeResp;
using internal::pkg::proto::event::DeviceInfoResp;
using internal::pkg::proto::event::EventConfirmReq;
using internal::pkg::proto::event::EventDesc;
using internal::pkg::proto::event::EventExportReq;
using internal::pkg::proto::event::EventExportResp;
using internal::pkg::proto::event::EventInfoReq;
using internal::pkg::proto::event::EventInfoResp;
using internal::pkg::proto::event::FileReq;
using internal::pkg::proto::event::SelectCondition;
using internal::pkg::proto::event::StringData;
using namespace xbrother::util;

namespace xbrother {
namespace xboard {

class EventApp : public IApp {
 public:
  static EventApp* GetInstance();

  int Init(IAppContext* cfg) override;

  int Start() override;

  int Stop() override;

  std::string GetName() override;

  std::string GetVersion() override;

  int AdvanceRPCSouth(const std::string& requestJsonStr, std::string& response);
  int AdvanceRPCNorth(const std::string& requestJsonStr, std::string& response);

 public:
  //对外接口
  int PostUpdateRules(const FileReq* request, Empty* response);
  int PostUpdateCompress(const FileReq* request, Empty* response);
  int PostEventInfo(const EventInfoReq* request, EventInfoResp* response);
  int PostEventConfirm(const EventConfirmReq* request, Empty* response);
  int GetDeviceInfo(const Empty* request, DeviceInfoResp* response);
  int GetAlarmType(const Empty* request, AlarmTypeResp* response);
  int GetAlarmLevel(const Empty* request, AlarmLevelResp* response);
  int PostEventExport(const EventExportReq* request, EventExportResp* response);
  int PostAlarmRule(const AlarmRuleReq* request, AlarmRuleResp* response);
  int GetRuleSchema(const Empty* request, StringData* response);
  int PostCompressRule(const AlarmRuleReq* request, AlarmRuleResp* response);

 public:
  std::shared_ptr<CTimerManager> GetTimerMgr() { return m_timerMgr; }
  // std::shared_ptr<SpotManager> GetSpotManager() { return m_spotMgr; }
  std::shared_ptr<ResourceManager> GetSpotManager() { return m_spotMgr; }

  //事件crud
  int AddEvent(const EventInfo& evetInfo);   //添加事件
  int DelEvent(const std::string& eventID);  //删除事件
  int UpdateEvent(const std::string& eventID,
                  const EventInfo& evetInfo);  //更改事件
  int RecoveEvent(const EventInfo& evetInfo);  //告警的事件恢复操作
  std::string GetRulePath() { return m_cfg->rule.rule_path; };

  void SetEventStorage(int maxEvent);
  void EventInfoToPB(const EventInfo& eventInfo, EventDesc* desc);
  std::string GetAlarmTypeName(Type alarmType);

  int SetAlramRuleFormB(std::map<std::string, std::vector<JSRule>> alarmRules);  //接收告警的规则
  // int DispatchAdvanceRPC(const std::string& requestJsonStr, std::string& response);//接收北向过来的业务
  int DispatchRule(const std::string& requestJsonStr, std::string& response);
  int AddRule(const string& reId, const string& rule, const string& type);     //新增规则
  int UpdateRule(const string& reId, const string& rule, const string& type);  //更新规则
  int GetRule(const string& reId, string& rule, const string& type);           //获取规则
  int DelRule(const string& reId, const string& type);                         //删除规则
  int ClearRule();                                                             //清除所有规则
  int GetEventCount() { return m_curEventNo; }
  void SetEventCount(const int64_t no) { m_curEventNo = no; }

 private:
  EventApp() = default;
  ~EventApp() = default;
  EventApp(const EventApp&) = delete;
  EventApp& operator=(const EventApp&) = delete;

  //规则解析相关
  int AnalyseRuleFile(const std::string& path);        //打开规则文件
  int AnalyseCompressFile(const std::string& path);    //打开压缩文件
  int ParseRuleMapFile(const std::string& fileName);   //解析事件规则文件
  int ParseCompressFile(const std::string& fileName);  //解析压缩规则文件
  int CreateProcessChain();                            //创建处理链
  int UpdateCompressProcess();                         //压缩规则更新

  int GetAllRulesFromDB();     //从数据库获取所有规则
  int AddFilterRulesToDB();    //从规则文件解析规则后保存到数据库
  int AddAlarmRulesToDB();     //从规则文件解析规则后保存到数据库
  int AddCompressRulesToDB();  //从规则文件解析规则后保存到数据库

  int AutoConfirm();  //删除规则产生的告警自动确认
  void EventConfigToMap();
  void UpdateSigleAlarmRule(const string& reId, const string& rule, const string& type);
  void UpdateSigleProcessChain(const string& reId);

  //测点数据处理
  int ProcessSpotValue(std::shared_ptr<SpotValue> boardinfo, std::shared_ptr<std::vector<SpotValue>> values);
  int ProcessSpotValue(SpotValue boardinfo, std::vector<SpotValue> values);

  int Event2Xlsx(const EventExportReq* request, EventExportResp* response);
  int Event2Csv(const EventExportReq* request, EventExportResp* response);

  //线程相关
  int TimerLoop();      //定时器循环检测
  int RecvSpotValue();  //接收测点数据
  int WriteDB();        //添加事件线程
  int UpdateDB();       //恢复事件线程
  int SetSpotStatus(const EventInfo& eventInfo);
  int RemoveSpotStatus(const std::string& reid);
  int BatchAddRule(const std::string& ruleMap);

 private:
  std::atomic<bool> m_started{false};  // app启停状态
  std::thread m_timerThread;           // 定时器线程
  std::thread m_recvSpotThread;        // 接收测点数据线程
  std::thread m_writeDBThread;         //事件添加线程
  std::thread m_updateDBThread;        //事件恢复线程
  static EventApp* g_pEventApp;        // App单实例

  std::shared_ptr<CTimerManager> m_timerMgr{nullptr};  //定时器管理器
  // std::shared_ptr<SpotManager> m_spotMgr{nullptr};
  std::shared_ptr<ResourceManager> m_spotMgr{nullptr};

  std::shared_ptr<EventConf> m_cfg{nullptr};  // 服务配置
  IBroker* m_processApp{nullptr};             // 上游的数据处理服务
  CollectApp* m_collectApp{nullptr};
  shared_ptr<IOutput> m_mqOutput{nullptr};
  shared_ptr<IOutput> m_dbOutput{nullptr};

  //规则相关
  std::mutex m_mutexRule;
  std::map<std::string, std::set<std::string>> m_setOldRules{};  //上一次的规则名集合，用于比较确认
  std::map<std::string, std::set<std::string>> m_setNewRules{};  //新的规则名集合，用于比较确认
  std::map<std::string, std::vector<JSRule>> m_mapAlarmRule{};
  std::map<std::string, std::vector<JSRule>> m_mapCompressRule{};
  std::map<std::string, std::vector<JSRule>> m_mapFilerRule{};

  std::shared_ptr<xbrother::IQueue> m_valueQueue{nullptr};  // spotvalue缓存
  std::shared_ptr<xbrother::IQueue> m_eventQueue{nullptr};  // 事件缓存
  std::map<std::string, int> m_procOrder{};                 //处理顺序
  std::map<std::string, std::vector<std::vector<std::shared_ptr<IProcessor>>>>
      m_procChain{};  //测点处理链：过滤、压缩、静态阈值算法和变化算法
  std::map<std::string, std::vector<std::shared_ptr<IProcessor>>> m_procOther;  //丢失事件和SOE事件

  //事件数据缓存
  std::mutex m_mutexEvent;
  std::map<int, std::string> m_mapAlarmType;
  std::map<int, std::string> m_mapAlarmLevel;
  std::map<int, std::string> m_mapConfirmStatus;
  int m_maxEvent{1000};
  int m_eventCount{0};
  int64_t m_curEventNo{0};
  std::shared_ptr<EventQueue> m_addEventCache;     //
  std::shared_ptr<EventQueue> m_recoveEventCache;  //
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

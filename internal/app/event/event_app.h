#pragma once

#include <atomic>
#include <memory>
#include <queue>
#include <shared_mutex>
#include <thread>

#include "internal/app/app.h"
#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/spot_manager.h"
#include "internal/app/event/timer.h"
#include "internal/pkg/broker/broker.h"
#include "internal/pkg/config/eventconf.h"
#include "internal/pkg/proto/event/event.pb.h"
//#include "pkg/util/encoding/excel/zip_reader.h"

using google::protobuf::Empty;
using internal::pkg::proto::event::EventInfoReq;
using internal::pkg::proto::event::EventInfoResp;
using internal::pkg::proto::event::EventConfirmReq;
using internal::pkg::proto::event::DeviceInfoResp;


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

 public:
  //对外接口
  int UpdateRules(const Empty* request, Empty* response);
  int GetEventInfo(const EventInfoReq* request, EventInfoResp* response);
  int EventConfirm(const EventConfirmReq* request, Empty* response);
  int GetDeviceInfo(const Empty* request, DeviceInfoResp* response);

 public:
  std::shared_ptr<CTimerManager> GetTimerMgr() { return m_timerMgr; }
  std::shared_ptr<SoptManager> GetSpotManager() { return m_spotMgr; }

  //事件crud
  int AddEvent(const EventInfo& evetInfo);
  int DelEvent(const std::string& eventID);
  int UpdateEvent(const std::string& eventID, const EventInfo& evetInfo);

 private:
  EventApp() = default;
  ~EventApp() = default;
  EventApp(const EventApp&) = delete;
  EventApp& operator=(const EventApp&) = delete;

  //规则解析相关
  int OpenZipFile(const std::string& path);           //打开压缩文件
  int ParseRuleMapFile(const std::string& fileName);  //解析规则文件
  int ParseGroupFile(const std::string& fileName);    //解析规则文件
  int ParsePlanFile(const std::string& fileName);     //解析规则文件
  int CreateProcessChain();                           //创建处理链
  int AutoConfirm();  //删除规则产生的告警自动确认
  int UpdateAutoConfirmToDB();

  //测点数据处理
  int ProcessSpotValue(std::shared_ptr<std::vector<SpotValue>> values);
  int ProcessSpotValue(std::vector<SpotValue> values);

  //线程相关
  int TimerLoop();      //定时器循环检测
  int RecvSpotValue();  //接收测点数据
  int RecvEvent();
  static void CheckEvent(void* param);  //检测过期事件

 public:
  //事件数据缓存
  std::shared_mutex m_mutexEvent;
  std::map<std::string, EventInfo> m_AllEvent{};  //所有事件，与数据库同步
  std::map<std::string, EventInfo> m_nextSaveEvent{};  //下一次需要入库的事件

 private:
  std::atomic<bool> m_started{false};  // app启停状态
  std::thread m_timerThread;           // 定时器线程
  std::thread m_recvSpotThread;        // 接收测点数据线程
  std::thread m_recvEventThread;       // 接收事件数据线程测试
  static EventApp* g_pEventApp;        // App单实例

  std::shared_ptr<CTimerManager> m_timerMgr{nullptr};  //定时器管理器
  // std::shared_ptr<IPluginManager> m_filterMgr{nullptr};    //过滤器管理器
  // std::shared_ptr<IPluginManager> m_compressMgr{nullptr};  //压缩器管理器
  // std::shared_ptr<IPluginManager> m_eventGenMgr{nullptr};  //事件生成器管理器
  //  std::shared_ptr<xbrother::excel::ZipReader> m_zipReader{nullptr}; //解压器
  std::shared_ptr<SoptManager> m_spotMgr{nullptr};

  std::shared_ptr<EventConf> m_cfg{nullptr};  // 服务配置
  IBroker* m_processApp{nullptr};             // 上游的数据处理服务

  //规则相关
  std::shared_mutex m_mutexRule;
  std::set<std::string> m_setOldRules{};  //上一次的规则名集合，，用于比较确认
  std::set<std::string> m_setNewRules{};  //新的规则名集合，用于比较确认
  std::map<std::string, std::vector<std::string>> m_mapRuleMap{};
  std::vector<JSGroup> m_vecGoups{};
  std::vector<JSPlan> m_vecPlan{};

  std::shared_ptr<xbrother::IQueue> m_valueQueue{nullptr};  // spotvalue缓存
  std::shared_ptr<xbrother::IQueue> m_eventQueue{nullptr};  // 事件缓存
  std::map<std::string, int> m_procOrder{};                 //处理顺序
  std::map<std::string, std::vector<std::vector<IProcessor*>>>
      m_rePrcChain{};  //测点处理链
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

#pragma once

#include <atomic>
#include <memory>
#include <thread>

#include "internal/app/app.h"
#include "internal/app/event/compress_plugin_manager.h"
#include "internal/app/event/event_struct.h"
#include "internal/app/event/eventgen_plugin_manager.h"
#include "internal/app/event/fliter_plugin_manager.h"
#include "internal/app/event/spot_manager.h"
#include "internal/app/event/timer.h"
#include "internal/pkg/broker/broker.h"
#include "internal/pkg/config/eventconf.h"
//#include "pkg/util/encoding/excel/zip_reader.h"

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
  // int addRule(const AddRuleReq * request, AddRuleResp* response);//增加规则
  // int delRule(const DelRuleReq * request, DelRuleResp* response);//删除规则
  // int updateRule(const UpdateRuleReq * request,UpdateRuleResp*
  // response);//更改规则 int	getRule(const OneRuleReq * request, OneRuleResp*
  // response);//获取某规则 int getRuleList(const AllRuleReq *
  // request,RuleListResp* response);//获取规则列表 int alarmConfirmation (const
  // ConfirmReq * request，Empty* response); int getEvent(const EventReq *
  // request, EventResp* response);//获取某事件 int getEventList(const
  // EventListReq * request,EventListResp* response);//获取事件列表,分批

 public:
  std::shared_ptr<CTimerManager> GetTimerMgr() { return m_timerMgr; }
  std::shared_ptr<SoptManager> GetSpotManager() { return m_spotMgr; }

 private:
  EventApp() {}
  ~EventApp() {}
  EventApp(const EventApp&) = delete;
  const EventApp& operator=(const EventApp&) = delete;

  //规则解析相关
  int OpenZipFile(const std::string& path);           //打开压缩文件
  int ParseRuleMapFile(const std::string& fileName);  //解析规则文件
  int ParseGroupFile(const std::string& fileName);    //解析规则文件
  int ParsePlanFile(const std::string& fileName);     //解析规则文件
  int CreateProcessChain();                           //创建处理链
  int ProcessSpotValue(std::shared_ptr<std::vector<SpotValue>> values);
  int ProcessSpotValue(std::vector<SpotValue> values);

  //线程相关
  int TimerLoop();                      //定时器循环检测
  int RecvSpotValue();                  //接收测点数据
  static void CheckEvent(void* param);  //检测过期事件

 private:
  std::shared_ptr<xbrother::IQueue> m_valueQueue{nullptr};  // spotvalue缓存

  std::atomic<bool> isStarted{false};  // app启停状态
  std::thread timer_thread;            // 定时器线程
  std::thread recv_value_thread;       // 接收测定线程
  static EventApp* g_pEventApp;        // App单实例

  std::shared_ptr<CTimerManager> m_timerMgr{nullptr};      //定时器管理器
  std::shared_ptr<IPluginManager> m_filterMgr{nullptr};    //过滤器管理器
  std::shared_ptr<IPluginManager> m_compressMgr{nullptr};  //压缩器管理器
  std::shared_ptr<IPluginManager> m_eventGenMgr{nullptr};  //事件生成器管理器
  std::shared_ptr<SoptManager> m_spotMgr{nullptr};
  // std::shared_ptr<xbrother::excel::ZipReader> m_zipReader{nullptr};  //解压器
  std::shared_ptr<EventConf> cfg_{nullptr};  // 服务配置
  IBroker* processApp_{nullptr};             // 上游的数据处理服务

  //规则相关
  std::map<std::string, std::vector<std::string>> m_mapRuleMap;
  std::vector<JSGroup> m_vecGoups;
  std::vector<JSPlan> m_vecPlan;
  //测点处理链
  std::map<std::string, std::vector<std::vector<IProcessor*>>> m_rePrcChain;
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

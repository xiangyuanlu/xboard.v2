#pragma once

#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "nats/src/nats.h"
#include "north_define.h"
//#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

class NatsClient {
  public:
  NatsClient(std::shared_ptr<TNorthOption> option);
  ~NatsClient();
  NatsClient() = delete;
  //初始化
  bool Init();
  //连接
  bool Connect();
  //断开连接，断开之后 client无法在连，待查看
  bool DisConnect();
  //重连
  bool ReConnect() { return true; }
  //启动
  void Start();
  //停止
  void Stop();
  //设置配置
  void SetOption(std::shared_ptr<TNorthOption> option);
  //获取配置
  std::shared_ptr<TNorthOption> GetOption();
  //任务线程处理
  void Run();
  //监控
  void Monitor();
  //推送测点数据
  void PushValue(const std::string& spotvalue, const std::string& resource_id, int status, int time);
  //处理数据
  void ProccessSpotValue();
  //获取连接状态
  ENorthStatus GetConnectStatus();

  private:
  std::string m_url;
  std::string m_subject;
  std::list<std::string> m_dataList;
  int m_pubCount;

  private:
  //配置
  std::shared_ptr<TNorthOption> m_option;
  // nats配置
  natsOptions* m_natsOpt;
  // nats连接
  natsConnection* m_natsConnect;
  //
  std::mutex m_mutex;
  //线程对象
  std::thread m_threadRun;
  //
  bool m_run;
};

}  // namespace xboard

}  // namespace xbrother

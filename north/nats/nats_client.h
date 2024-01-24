#pragma once

#include <nats.h>

#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "north/util/north_define.h"
#include "pkg/util/log/log.h"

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
  //推送测点数据
  void PushValue(const std::string& spotvalue);
  //处理数据
  void ProccessSpotValue();
  //获取连接状态
  std::string GetConnectStatus();
  //提供设置topic的接口，新版本不用默认的topic,为了兼容老版本用默认的topic
  void SetSubject(const std::string& subject);
  //新版本的测点数据推送测(数据格式为pb)
  void PushValueNew(const std::string& spotvalue);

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
  //队列锁
  std::mutex m_mutex;
  //线程对象
  std::thread m_threadRun;
  //线程控制
  bool m_run;

  bool m_connected;
};

}  // namespace xboard

}  // namespace xbrother

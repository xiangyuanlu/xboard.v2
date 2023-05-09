// B接口客户端，使用soap客户端与SC进行通信
//客户端创建即运行
/*
测试报文
LOGIN
SUREADY
ASK_SCHEMECONFIG
SEND_FACTORYCONFIG
ASK_FACTORYCONFIG
SEND_ALARM
*/
#pragma once

#include <nlohmann/json.hpp>

#include "b_conf.h"
#include "webservice/soap_client_factory.h"

namespace xbrother {
namespace xboard {

//客户端状态，用于界面显示和判断状态机
enum class BClientState {
  Init,         // 初始状态，加载配置文件等，等待注册
  Registering,  // 正在注册，包括正在等待SC响应和注册失败，等待下一次注册
  Serving,      // 已经注册，正常通信
  Destroyed,    // 被销毁，生命周期结束
  BadServer,    // SC采集器引起的异常
  Abnormal,     // 由于其他原因引起的通信异常
  Reserve,      // 预留
  Unknown       // 未知状态
};

class BClient {
 public:
  BClient() = default;
  BClient(const std::shared_ptr<SoapMessageProxy>& messageProxy, const ClientConf& clientConf)
      : m_clientFactory(messageProxy, clientConf.simultaneousHttpNum, clientConf.requestTimeOut),
        m_clientState(BClientState::Init) {}
  virtual ~BClient() = default;

  //调试用
  // bool SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback);

  inline BClientState GetClientState() { return m_clientState; }

  //更新配置
  virtual void UpdateOption(const nlohmann::json& cfg) = 0;
  //异步注册,并开启持续业务(如果有
  virtual void Start() = 0;
  //停止持续业务
  virtual void Stop() = 0;

 protected:
  SoapClientFactory m_clientFactory;        //提供soap client
  std::atomic<BClientState> m_clientState;  //客户端状态
};
}  // namespace xboard
}  // namespace xbrother

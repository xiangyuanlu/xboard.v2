// B接口客户端，使用soap客户端与SC进行通信
//原则上，每个客户端都可以使用自己的wsdl(SC->SC)
//客户端创建即运行
#pragma once

#include <nlohmann/json.hpp>

#include "b_conf.h"
#include "internal/app/event/event_struct.h"
#include "soap_template_mgr.h"
#include "webservice/soap_client_factory.h"

namespace xbrother {
namespace xboard {

//客户端状态，用于界面显示和判断状态机
enum class BClientState {
  //归为初始化

  Init,         // 初始状态，加载配置文件等，等待注册
  Registering,  // 正在注册，包括正在等待SC响应和注册失败，等待下一次注册

  //归为通信正常

  Serving,  // 已经注册，正常通信

  //归为通信异常

  BadServer,  // SC采集器引起的异常
  Abnormal,   // 由于其他原因引起的通信异常

  //以下暂未使用

  Destroyed,  // 被销毁，生命周期结束
  Reserve,    // 预留
  Unknown     // 未知状态
};

//返回类型，避免业务判断错误码
enum class ResponseType {
  Success,        //完全成功
  ServerFailure,  // soap状态码非200,包含解码失败
  DataFailure     //有返回数据，但不是SUCCESS
};

class BClient {
 public:
  BClient() = default;
  BClient(const ClientConf& clientConf, const std::string& fileDir)
      : soapTemplateMgr(fileDir + clientConf.SCwsdlName),
        m_clientFactory(clientConf.simultaneousHttpNum, clientConf.requestTimeOut),
        m_fileHome(fileDir),
        m_clientState(BClientState::Init) {}
  virtual ~BClient() = default;
  //获取名称
  inline std::string GetName() { return m_name; }
  //获取客户端状态
  inline BClientState GetClientState() { return m_clientState; }
  //创建报文代理(添加客户端时调用)
  virtual void InitMessageProxy() = 0;
  // SC更新配置(如有需要，自行Start())
  virtual bool SCUpdateOption(const nlohmann::json& sourceJson) = 0;
  //平台更新配置(如有需要，自行Start())
  virtual bool UpdateOption(const nlohmann::json& sourceJson) = 0;
  //平台获取配置,返回是否有更新
  virtual bool GetOption(nlohmann::json& result, bool includeTemplate = true) = 0;
  //异步注册,并开启持续业务
  virtual void Start() = 0;
  //停止持续业务
  virtual void Stop() = 0;
  //释放资源,Center主动调用
  virtual void Release() = 0;
  //上报数据，可供外部调用；外部调用前，应先检查m_clientState，避免浪费性能
  //在内部做错误拦截和日志
  virtual ResponseType SendToSCRegister(const SoapMessage& req, SoapResponse& resp) = 0;
  virtual ResponseType SendToSCWorker(const SoapMessage& req, SoapResponse& resp) = 0;
  /*发送调试报文,返回收发包结果
  {
    "command":{pkType}
    "reqTime":"xxx",
    "respTime":"xxx",
    "req":{xmlRequest},
    "resp":{xmlResponse}
  }
  */
  virtual bool CommandLog(const std::string& reqArgs, std::string& result) = 0;

  // virtual bool UploadAlarm(const EventInfo& eventInfo) = 0;

  // virtual bool UploadUnreportedAlarms(std::vector<EventInfo>& events) = 0;

  // virtual bool AskSchemeconfig() = 0;

  // virtual bool AskFactotyConfig() = 0;

  // virtual bool SendFactotyConfig() = 0;

 protected:
  SoapTemplateMgr soapTemplateMgr;
  SoapClientFactory m_clientFactory;        //提供soap client
  std::string m_fileHome;                   //客户端文件目录
  std::string m_name;                       //接口名称
  std::atomic<BClientState> m_clientState;  //客户端状态
};
}  // namespace xboard
}  // namespace xbrother

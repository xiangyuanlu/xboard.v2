/*
报文类型
LOGIN 101
SUREADY 103
ASK_SCHEMECONFIG 201
ASK_FACTORYCONFIG 301
SEND_FACTORYCONFIG 303
SEND_ALARM 601
*/
#pragma once
#include <condition_variable>

#include "src/b_client.h"

namespace xbrother {
namespace xboard {

//注册配置
struct RegisterConf {
  std::string name;      //注册认证用户名
  std::string password;  //注册认证密码
  std::string IP;        //注册机IP,用于标识
  std::string URL;       //注册机URL
};

//用于主动上报SC业务
struct CTCCSCConf {
  std::string IP;       //采集机IP
  std::string port;     //采集机端口
  std::string address;  //采集机url路径
  std::string URL;      //采集机URL
};

class CTCCClient : public BClient {
 public:
  CTCCClient(const ClientConf& clientConf, const std::string& fileDir)
      : BClient(clientConf, fileDir), m_runFlag(false) {}

  static std::string GetStatusDescription(BClientState clientState);

  void InitMessageProxy() override;

  bool SCUpdateOption(const nlohmann::json& sourceJson) override;

  bool UpdateOption(const nlohmann::json& sourceJson) override;

  bool GetOption(nlohmann::json& result, bool includeTemplate = true) override;

  void Start() override;

  void Stop() override;

  void Release() override;

  ResponseType SendToSCRegister(const SoapMessage& req, SoapResponse& resp) override;

  ResponseType SendToSCWorker(const SoapMessage& req, SoapResponse& resp) override;

 public:
  bool UploadAlarm(const EventInfo& eventInfo);

  bool UploadUnreportedAlarms(std::vector<EventInfo>& events);

  bool CommandLog(const std::string& reqArgs, std::string& result);

  bool AskSchemeconfig();

  bool AskFactotyConfig();

  bool SendFactotyConfig();

  int GetTrytime() { return m_tryTime; }

 private:
  void Run();

  bool Login();

  bool CheckLogin();

  bool CheckSCWorkerAvailable();

  void Heartbeat();

 private:
  SoapMessage CreateRequestMsg(const std::string& pkType, const nlohmann::json& args);

 private:
  RegisterConf m_registerConf;       // SC注册机配置
  CTCCSCConf m_SCConf;               // SC采集机配置
  std::thread m_processThread;       //主线程，注册和持久化业务
  std::atomic<bool> m_runFlag;       //运行状态。如果为false，停止所有活动
  std::mutex m_runMtx;               //运行状态互斥量
  std::condition_variable m_runVar;  //运行状态条件变量

  std::shared_ptr<SoapMessageConverter> m_registerRespMsgCvt;  //注册机回包的解码器
  std::shared_ptr<SoapMessageConverter> m_regularRespMsgCvt;   //无时间戳和签名的解码器
  int m_tryTime{0};
};

}  // namespace xboard
}  // namespace xbrother

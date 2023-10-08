/*
报文类型
LOGIN 登录
SEND_ALARM 告警上报
SEND_DEV_CONF_DATA 上报动环设备配置变更数据
*/
#pragma once
#include <condition_variable>

#include "HNEP_message.h"
#include "alarm/failed_alarm_recorder.h"
#include "src/b_client.h"

namespace xbrother {
namespace xboard {

// SC配置(湖南电力不区分注册和采集机)
struct HNEPSCConf {
  std::string name;      // 认证用户名
  std::string password;  // 认证密码
  std::string IP;        // SC IP,用于标识
  std::string port;      // SC port,用于回显
  std::string address;   // SC address,用于回显
  std::string URL;       // SC webservice URL
};

class HNEPContext;

class HNEPClient : public BClient, public FailedAlarmRecorder {
 public:
  HNEPClient(const ClientConf& clientConf, const std::string& fileDir)
      : BClient(clientConf, fileDir), m_context(nullptr), m_runFlag(false) {}

  HNEPClient(const ClientConf& clientConf, const std::string& fileDir, std::size_t failedPos)
      : BClient(clientConf, fileDir), FailedAlarmRecorder(failedPos), m_context(nullptr), m_runFlag(false) {}

  static std::string GetStatusDescription(BClientState clientState);

  void InitMessageProxy() override;

  bool SCUpdateOption(const nlohmann::json& sourceJson) override { return false; }

  bool UpdateOption(const nlohmann::json& sourceJson) override;

  bool GetOption(nlohmann::json& result, bool includeTemplate = true) override;

  void Init(HNEPContext* context);

  void Start() override;

  void Stop() override;

  void Release() override;

  ResponseType SendToSCRegister(const SoapMessage& req, SoapResponse& resp) override;

  ResponseType SendToSCWorker(const SoapMessage& req, SoapResponse& resp) override;

 public:
  void SetReconnectCallback(std::function<void()> func) { m_reconnectCallback = func; }

  bool CommandLog(const std::string& reqArgs, std::string& result);

  bool UploadAlarms(std::vector<std::shared_ptr<TAlarm>> alarms);

  bool ReUploadAlarm(std::vector<std::shared_ptr<TAlarm>> alarms);

  bool SendDevConfData(const SendDevConfDataInfo& reqInfo);

  //该客户端是否在目标IP注册
  bool LoginInIP(const std::string& targetIP) { return targetIP == m_SCConf.IP; }

  void GetLoginInfo(std::string& userName, std::string& password);

 private:
  void Run();

  bool Login();

  void WaitReconnect();

  void UploadFailedAlarms();

  void SendDevConfData();

  void OnRequestSuccess();

  void OnRequestFailed();

 private:
  SoapMessage CreateRequestMsg(const std::string& pkType, const nlohmann::json& args);

 private:
  HNEPContext* m_context;
  HNEPSCConf m_SCConf;               // SC配置信息
  std::thread m_processThread;       //主线程，注册和持久化业务
  std::atomic<bool> m_runFlag;       //运行状态。如果为false，停止所有活动
  std::mutex m_runMtx;               //运行状态互斥量
  std::condition_variable m_runVar;  //运行状态条件变量

  std::mutex m_reloginMtx;               //重新登录互斥量
  std::condition_variable m_reloginVar;  //重新登录条件变量

  std::function<void()> m_reconnectCallback;
  std::atomic<int> m_failedRequestCount;  //报文失败次数,上限为5(没必要叠加，超过三次即通信异常)
};

}  // namespace xboard
}  // namespace xbrother

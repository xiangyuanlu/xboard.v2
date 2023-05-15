#pragma once
#include <condition_variable>

#include "src/b_client.h"

namespace xbrother {
namespace xboard {

//客户端配置(页面参数) 只用于注册和注册验证
struct CTCRegisterConf {
  std::string name;       //注册认证用户名
  std::string password;   //注册认证密码
  std::string SCAddress;  // SC注册机IP+端口+地址
};

//用于主动上报业务
struct CTCSCConf {
  std::string SCAddress;  // SC采集机IP+端口+地址
};

class CTCClient : public BClient {
 public:
  CTCClient(const std::shared_ptr<SoapMessageProxy>& messageProxy, const ClientConf& clientConf,
            CTCRegisterConf&& registerConf);

  virtual void UpdateOption(const nlohmann::json& cfg);

  virtual void Start();

  virtual void Stop();

 private:
  void Run();

  bool Login();

 private:
  CTCRegisterConf m_registerConf;    // SC注册机配置
  CTCSCConf m_SCConf;                // SC采集机配置
  std::atomic<bool> m_runFlag;       //运行状态。如果为false，停止所有活动
  std::mutex m_runMtx;               //运行状态互斥量
  std::condition_variable m_runVar;  //运行状态条件变量
};

}  // namespace xboard
}  // namespace xbrother

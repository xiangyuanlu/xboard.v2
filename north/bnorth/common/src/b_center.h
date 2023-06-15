// 每一种运营商的B接口，实际上是一个独立的xxxB接口，northName和protocol均不相同
// BCenter这里只做基本的调度，初始化和详细功能在运营商center中实现
#pragma once
#include <atomic>
#include <thread>

#include "b_client_mgr.h"
#include "b_ftp_mgr.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/queue/queue.h"
#include "resource/resource_mgr.h"

namespace xbrother {
namespace xboard {

class BAlarmMgr;
class StorageMgr;
class SpotCache;
class BFtpServerMgr;

class BCenter {
 public:
  BCenter();
  virtual ~BCenter() = default;

  int InitPlatform(INorthPlatform* pl);

  int StartPlatformThreads();

  void StopPlatformThreads();

  int Control(const std::string& spot_id, const std::string& value);

  std::shared_ptr<BFtpServerMgr> GetFTPServerMgr() { return m_ftpServerMgr; }

  std::shared_ptr<BClientMgr> GetClientMgr() { return m_clientMgr; }

  std::shared_ptr<BAlarmMgr> GetAlarmMgr() { return m_alarmMgr; }
  std::shared_ptr<StorageMgr> GetStorageMgr() { return m_storageMgr; }

 protected:
  int SetCommandArg(const std::string& dirPath, const std::string& commandArgs);

  bool CheckUploadedFile(const std::string& commitedName, const std::string& targetName, const char* defaultName,
                         const std::string& sourceDir, const std::string& targetDir);

  bool CheckUploadedFile(const std::string& commitedName, const std::string& targetName, const char* defaultName,
                         const std::string& dirPath);

  void AdvancedSuccess(std::string& body);

  nlohmann::json GetSuccessMsg();

  void AdvancedError(std::string& body);

  void SetCallBack();

 private:
  void PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body);
  void UpdateValue(const std::shared_ptr<SpotValue> boardValue,
                   const std::shared_ptr<std::vector<SpotValue>> spotValues);

  void PushEvent(std::shared_ptr<EventInfo> eventInfo);

  void RecvSpotValue();
  void RecvEvent();

  int SubscribeSpotValue();
  int SubscribeEvent();

 protected:
  INorthPlatform* m_pl{nullptr};  //框架回调指针

  std::shared_ptr<xbrother::IQueue> m_valueQueue;  // 平台spotvalue队列(测点值数组指针)
  std::shared_ptr<xbrother::IQueue> m_eventQueue;  // event缓存

  std::shared_ptr<SpotCache> m_spotCache;  //测点值缓存，来自ResourceMgr

  std::shared_ptr<BAlarmMgr> m_alarmMgr{nullptr};
  std::shared_ptr<StorageMgr> m_storageMgr{nullptr};
  std::shared_ptr<BFtpServerMgr> m_ftpServerMgr{nullptr};
  std::shared_ptr<BClientMgr> m_clientMgr{nullptr};

  //维护持久运行的线程，以防止多起
  std::thread m_valueThread;  // spotvalue处理线程
  std::thread m_eventThread;  // events处理线程

  std::atomic<bool> m_runFlag;                                   //整个北向的运行状态
  std::shared_ptr<fineftp::FtpServer> m_fineftpServer{nullptr};  // ftp服务器
};

}  // namespace xboard
}  // namespace xbrother

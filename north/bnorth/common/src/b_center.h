// 每一种运营商的B接口，实际上是一个独立的xxxB接口，northName和protocol均不相同
// BCenter这里只做基本的调度，初始化和详细功能在运营商center中实现
#pragma once
#include <atomic>
#include <thread>

#include "alarm/b_alarm_mgr.h"
#include "b_ftp_mgr.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/queue/queue.h"
#include "resource/spot_cache.h"
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

class BCenter {
 public:
  virtual ~BCenter() = default;

  int InitPlatform(INorthPlatform* pl);

  int StartPlatformThreads();

  void StopPlatformThreads();

  int Control(const std::string& spot_id, const std::string& value);

 protected:
  virtual void PushEvent(std::shared_ptr<EventInfo> eventInfo) = 0;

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
  void UpdateValue(const std::shared_ptr<SpotValue>& boardValue,
                   const std::shared_ptr<std::vector<SpotValue>>& spotValues);

  void RecvSpotValue();
  void RecvEvent();

  int SubscribeSpotValue();
  int SubscribeEvent();

 protected:
  INorthPlatform* m_pl;  //框架回调指针

  std::shared_ptr<xbrother::IQueue> m_valueQueue;  // 平台spotvalue队列(测点值数组指针)
  std::shared_ptr<xbrother::IQueue> m_eventQueue;  // event缓存

  SpotCache m_spotCache;  //测点值缓存

  std::unique_ptr<BAlarmMgr> m_alarmMgr;
  std::unique_ptr<StorageMgr> m_storageMgr;
  std::unique_ptr<BFtpServerMgr> m_ftpServerMgr;

  //维护持久运行的线程，以防止多起
  std::thread m_valueThread;  // spotvalue处理线程
  std::thread m_eventThread;  // events处理线程

  std::atomic<bool> m_runFlag;  //整个北向的运行状态
};

}  // namespace xboard
}  // namespace xbrother

#pragma once
#include <condition_variable>
#include <string>
#include <mutex>
#include <atomic>
#include "iec61850_client.h"

enum NetworkIndex { A = 0,
                    B = 1,
                    unKnown = 3 };
struct NetParam {
  std::string IPA;
  std::string IPB;
  int port;
  NetParam(const std::string& ip1, const std::string& ip2, int p) {
    IPA = ip1;
    IPB = ip2;
    port = p;
  }
};

class IEC61850Model;
namespace iec61850 {
class IBusiness {
 public:
  virtual bool start() = 0;
  virtual bool stop() = 0;
  virtual bool restart() = 0;
  virtual bool exit() = 0;
  virtual bool collect() = 0;
};
class IConnection {
 public:
  virtual IedConnection GetRunningConn() = 0;
  virtual std::string GetRunningIP() = 0;
  virtual bool getTerminalFlag() = 0;
  virtual void Close() = 0;
  virtual bool exit() = 0;
  virtual bool available() = 0;
  virtual IedClientError Connect() = 0;
  // 在 RunningConn 上做一次带串行锁+短超时的安全读，探活/激活复用。^M
  // 返回 IED_ERROR_OK 表示服务端真实响应了数据请求。^M
  // probeReady_==false 时返回 IED_ERROR_UNKNOWN。^M
  virtual IedClientError SafeProbeRead() = 0;

  std::mutex mu_cv;  //保护 cv
  // std::condition_variable cv;  // 换网时触发/退出时触发
  std::shared_ptr<NetParam> netParam;  //网络参数，IPA，IPB，port
  volatile bool is_close = 0;
  std::weak_ptr<IEC61850Model> model_;

  // ---- 锁死检测相关：探活/激活用的已知数据对象 ----^M
  std::mutex probeMu_;                            // 保护下列 probe 字段^M
  std::string probeRef_;                          // 已验证可读的对象引用^M
  eFunctionalConstraint probeFc_ = IEC61850_FC_NONE; // 已验证可读的对象功能约束^M
  std::atomic<bool> probeReady_{false}; // 已验证可读的对象是否已准备好^M

  // 第二步(可选)：保活线程是否对运行网追加 SafeProbeRead 探活，受 lockProbeReplace 控制，默认关^M
  std::atomic<bool> probeReplace_{false};
  // 重入安全：报告回调线程只置位，由 collect 线程异步执行探活点发现(见方案 B1/3.2)^M
  std::atomic<bool> needDiscover_{false};

  // 序列化所有对 RunningConn 的数据调用（读/探活/激活），见方案 5.1  ^M
  std::recursive_mutex connCallMu_; // 保护所有对 RunningConn 的数据调用^M
};

}  // namespace iec61850

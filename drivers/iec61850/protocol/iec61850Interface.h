#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>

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
  virtual ~IBusiness() = default;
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

  IedClientError SafeProbeRead() {
    std::string ref;
    eFunctionalConstraint fc = IEC61850_FC_NONE;
    {
      std::lock_guard<std::mutex> guard(probeMu_);
      if (!probeReady_.load()) return IED_ERROR_UNKNOWN;
      ref = probeRef_;
      fc = probeFc_;
    }

    if (ref.empty() || fc == IEC61850_FC_NONE) return IED_ERROR_UNKNOWN;

    std::lock_guard<std::recursive_mutex> guard(connCallMu_);
    IedConnection conn = GetRunningConn();
    if (conn == nullptr ||
        IedConnection_getState(conn) != IED_STATE_CONNECTED) {
      return IED_ERROR_NOT_CONNECTED;
    }

    const uint32_t originalTimeout = IedConnection_getRequestTimeout(conn);
    IedConnection_setRequestTimeout(conn, 2000);
    IedClientError error = IED_ERROR_UNKNOWN;
    MmsValue* value = IedConnection_readObject(conn, &error, ref.c_str(), fc);
    IedConnection_setRequestTimeout(conn, originalTimeout);
    if (value == nullptr && error == IED_ERROR_OK) {
      error = IED_ERROR_UNKNOWN;
    }
    if (value != nullptr) MmsValue_delete(value);
    return error;
  }

  std::mutex mu_cv;  //保护 cv
  // std::condition_variable cv;  // 换网时触发/退出时触发
  std::shared_ptr<NetParam> netParam;  //网络参数，IPA，IPB，port
  volatile bool is_close = 0;
  std::weak_ptr<IEC61850Model> model_;

  std::mutex probeMu_;
  std::string probeRef_;
  eFunctionalConstraint probeFc_ = IEC61850_FC_NONE;
  std::atomic<bool> probeReady_{false};
  std::atomic<bool> probeReplace_{false};
  std::atomic<bool> needDiscover_{false};

  // Serializes report setup, polling reads and anti-lock probe reads.
  std::recursive_mutex connCallMu_;
};

}  // namespace iec61850

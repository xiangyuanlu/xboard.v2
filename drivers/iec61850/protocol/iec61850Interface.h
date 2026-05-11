#pragma once
#include <condition_variable>

#include "iec61850_client.h"

enum NetworkIndex { A = 0,
                    B = 1,
                    unKnown = 3 };
// NetParam 字段仅在 agent 构造阶段写入；连接层 ConnectionListen /
// ConnectionRecoverer 进入循环前会拷贝 reconnectRetries / reconnectInterval
// 到本地常量，connectTimeout 只在 Connect() 里读一次。任何运行时热更新
// 都必须通过 Close()+Connect() 重建线程，否则新值不会生效。
struct NetParam {
  std::string IPA;
  std::string IPB;
  int port;
  int connectTimeout = 2000;
  int reconnectRetries = 2;
  int reconnectInterval = 500;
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

  std::mutex mu_cv;  //保护 cv
  // std::condition_variable cv;  // 换网时触发/退出时触发
  std::shared_ptr<NetParam> netParam;  //网络参数，IPA，IPB，port
  volatile bool is_close = 0;
  std::weak_ptr<IEC61850Model> model_;
};

}  // namespace iec61850

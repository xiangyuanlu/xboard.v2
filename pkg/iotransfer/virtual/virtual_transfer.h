#include <stdint.h>

#include <random>
#include <string>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "base/transfer.h"
#include "macro.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/macro.h"
#endif

using std::default_random_engine;

BEGIN_TRANSFER_NAMESPACE

class VirtualTransfer : public ITransfer {
  public:
  VirtualTransfer();
  virtual ~VirtualTransfer();

  // ITransfer接口的TCP方式实现
  int Connect();
  int Close();
  int Send(const char* buf, size_t len);
  int Recv(char* buf, size_t len);
  int Recv(char* buf, size_t buf_len, int tmo_ms);
  int Flush();
  void Destroy();
  bool IsConnected();
  void Reset(const std::string& param);

  private:
  // 设置TCP为非阻塞，NODEALY、NOLIGER
  int SetSockOptions();

  // 执行异步connect，并根据超时时间返回
  int ConnectNonb();
  //重连操作
  bool isConnectd();

  // TODO(jzhli) 转成公共函数
  int HandleReady(int fd, int timeout, int read_ready, int write_ready, int exception_ready);
  int HandleReadReady(int fd, int timeout);
  int HandleWriteReady(int fd, int timeout);

  private:
  char last_addr_;
  char last_cmd_;
  uint16_t base_addr_;
  uint16_t count;
  default_random_engine rand;  // NOSONAR
};

END_TRANSFER_NAMESPACE

#pragma once

#include <string>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "WzSerialPort.h"
#include "base/transfer.h"
#else
#include "WzSerialPort.h"
#include "pkg/iotransfer/base/transfer.h"

#endif

namespace xbrother {
namespace transfer {

class ComTransfer : public ITransfer {
  public:
  ComTransfer(const std::string &commName, int baudrate, int parity, const std::string &addr, int databit, int stopbit, int flow_control, int timeout = 1000);
  ComTransfer(const std::string &commName, int timeout = 1000);

  virtual ~ComTransfer();
  int Connect();
  int Close();
  int Flush();  //刷新socket/comm读缓存区
  int Send(const char *buf, size_t len);
  int Recv(char *buf, size_t len);
  int Recv(char *buf, size_t buf_len, int tmo_ms);
  // int SendWithParam(const char *buf, size_t len, std::map<std::string, std::string> param);
  // int RecvWithParam(char *buf, size_t len, std::map<std::string, std::string> param, int tmo_ms = 0);
  bool IsConnected();
  void Reset(const std::string &param);

  private:
  int CloseWithReason(const char *reason);
  WzSerialPort port_;
  bool is_params_complete = true;
};

}  // namespace transfer
}  // namespace xbrother

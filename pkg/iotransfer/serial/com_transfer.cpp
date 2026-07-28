

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "serial/com_transfer.h"

#include "log/log.h"
#include "strings/x_split.h"
#else

#include "pkg/iotransfer/serial/com_transfer.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"

#endif

namespace xbrother {
namespace transfer {

ComTransfer::ComTransfer(const std::string &commName, int baudrate, int parity, const std::string &addr, int databit, int stopbit, int flow_control,
                         int timeout)
    : port_(timeout, commName, baudrate, parity, addr, databit, stopbit, flow_control) {
  Debug(
      "comm transfer params info commName:{},baudrate:{},parity:{},addr:{},"
      "databit:{}, stopbit:{}, flow_control:{},timeout:{}",
      commName, baudrate, parity, addr, databit, stopbit, flow_control, timeout);
}
ComTransfer::ComTransfer(const std::string &commName, int timeout) : port_(timeout, commName, 9600, 0, "1", 8, 1, 0), is_params_complete(false) {
  Debug("comm transfer params info commName:{},timeout:{},is_params_complete:{}", commName, timeout, is_params_complete);
}
ComTransfer::~ComTransfer() { CloseWithReason("ComTransfer destructor"); }
int ComTransfer::Connect() {
  if (is_params_complete)
    return port_.open();
  else
    return port_.openOnly();
}
int ComTransfer::Close() {
  return CloseWithReason("ComTransfer Close");
}
int ComTransfer::CloseWithReason(const char *reason) {
  port_.close(reason);
  return 0;
}
int ComTransfer::Flush() {
  if (!IsConnected()) {
    if (Connect() < 0) {
      return -1;
    }
  }
  return port_.flushRreadBuffer();
}
int ComTransfer::Send(const char *buf, size_t len) {
  if(0 == len){
    return 0;
  }
  return port_.send(buf, len);
}
int ComTransfer::Recv(char *buf, size_t len) {
  int ret = port_.receive(buf, len);
  if (ret < 0 && port_.isLastReceiveFatal()) {
    Error("ComTransfer recv fatal error, errno:{} close serial", port_.lastReceiveErrno());
    CloseWithReason("ComTransfer Recv fatal");
  }
  return ret;
}
int ComTransfer::Recv(char *buf, size_t buf_len, int tmo_ms) { 
  int ret = port_.receive(buf, buf_len, tmo_ms);
  if (ret < 0 && port_.isLastReceiveFatal()) {
    Error("ComTransfer recv fatal error, errno:{} close serial", port_.lastReceiveErrno());
    CloseWithReason("ComTransfer Recv timeout fatal");
  }
  return ret;
}

// int ComTransfer::SendWithParam(const char *buf, size_t len, std::map<std::string, std::string> param) { return 0; }
// int ComTransfer::RecvWithParam(char *buf, size_t len, std::map<std::string, std::string> param, int tmo_ms) { return 0; }

bool ComTransfer::IsConnected() { return port_.isConnected(); }
void ComTransfer::Reset(const std::string &param) {
  if ("cancel" == param) {
    // 唤醒可能正阻塞在串口 poll 上的采集线程（看门狗/停止采集/缩容场景）。
    port_.interrupt();
    return;
  }
  if ("active" == param) {
    return;
  }
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(param, ";", "=", maps);

  // 根据transfer创建对应的实例
  auto pos_transfer = maps.find("transfer");
  if (pos_transfer == maps.end()) {
    Error("reset param is error info:{}", param);
    return;
  }
  if (maps.find("stopbits") == maps.end()) return;

  std::string stopBit = maps["stopbits"];
  if (stopBit == "1.5") {
    maps["stopbits"] = "3";
  }
  if (maps["parity"] == "None") {
    maps["parity"] = "0";
  } else if (maps["parity"] == "Even") {
    maps["parity"] = "2";
  } else if (maps["parity"] == "Odd") {
    maps["parity"] = "1";
  } else if (maps["parity"] == "Mark") {
    maps["parity"] = "3";
  } else if (maps["parity"] == "Space") {
    maps["parity"] = "4";
  }

  //"flow_control" value="None,RTS/CTS,XON/XOFF,DTR/DSR"
  std::string flow_con = maps["flow_control"];
  if ((flow_con == "None") || (flow_con == "DTR/DSR")) {
    maps["flow_control"] = "0";
  } else if (flow_con == "RTS/CTS") {
    maps["flow_control"] = "2";
  } else if (flow_con == "XON/XOFF") {
    maps["flow_control"] = "1";
  }

  port_.reset(maps["com"], stoi(maps["baudrate"]), stoi(maps["parity"]), maps["addr"], stoi(maps["databits"]), stoi(maps["stopbits"]),
              stoi(maps["flow_control"]), stoi(maps["timeout"]));
  return;
}
}  // namespace transfer
}  // namespace xbrother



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

ComTransfer::ComTransfer(const std::string &commName, int baudrate, int parity, const std::string &addr, int databit,
                         int stopbit, int flow_control, int timeout)
    : port_(timeout, commName, baudrate, parity, addr, databit, stopbit, flow_control) {
  Debug(
      "comm transfer params info commName:{},baudrate:{},parity:{},addr:{},"
      "databit:{}, stopbit:{}, flow_control:{},timeout:{}",
      commName, baudrate, parity, addr, databit, stopbit, flow_control, timeout);
}
ComTransfer::~ComTransfer() { Close(); }
int ComTransfer::Connect() { return port_.open(); }
int ComTransfer::Close() {
  port_.close();
  return 0;
}
int ComTransfer::Flush() { return port_.flushRreadBuffer(); }
int ComTransfer::Send(const char *buf, size_t len) { return port_.send(buf, len); }
int ComTransfer::Recv(char *buf, size_t len) { return port_.receive(buf, len); }
int ComTransfer::Recv(char *buf, size_t buf_len, int tmo_ms) { return port_.receive(buf, buf_len, tmo_ms); }
bool ComTransfer::IsConnected() { return port_.isConnected(); }
void ComTransfer::Reset(const std::string &param) {
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(param, ";", "=", maps);

  // 根据transfer创建对应的实例
  auto pos_transfer = maps.find("transfer");
  if (pos_transfer == maps.end()) {
    Error("reset param is error info:{}", param);
    return;
  }

  std::string stopBit = maps["stopbits"];
  if (stopBit == "1.5") {
    maps["stopbits"] = "3";
  }
  if (maps["parity"] == "None") {
    maps["parity"] = "0";
  } else if (maps["parity"] == "Event") {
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

  port_.reset(maps["com"], stoi(maps["baudrate"]), stoi(maps["parity"]), maps["addr"], stoi(maps["databits"]),
              stoi(maps["stopbits"]), stoi(maps["flow_control"]), stoi(maps["timeout"]));
  return;
}
}  // namespace transfer
}  // namespace xbrother

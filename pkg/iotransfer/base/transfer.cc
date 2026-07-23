/*
 * @Description: 根据参数创建具体的通信方式
 * @Author: your name
 * @LastEditors: Please set LastEditors
 * @Date: 2019-05-11 18:51:51
 * @LastEditTime: 2019-06-12 17:03:47
 */

#include <map>
#include <string>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "log/log.h"
#include "pkg/iotransfer/tcp/tcp_server_transfer.h"
#include "serial/com_transfer.h"
#include "strings/x_split.h"
#include "tcp/tcp_transfer.h"
#include "transfer.h"
#include "udp/udp_common_server_transfer.h"
#include "udp/lua_udp_server_transfer.h"
#include "udp/udp_server_transfer.h"
#include "udp/udp_transfer.h"
#include "version.h"
#include "virtual/virtual_transfer.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/base/version.h"
#include "pkg/iotransfer/serial/com_transfer.h"
#include "pkg/iotransfer/tcp/tcp_server_transfer.h"
#include "pkg/iotransfer/tcp/tcp_transfer.h"
#include "pkg/iotransfer/udp/udp_common_server_transfer.h"
#include "pkg/iotransfer/udp/lua_udp_server_transfer.h"
#include "pkg/iotransfer/udp/udp_server_transfer.h"
#include "pkg/iotransfer/udp/udp_transfer.h"
#include "pkg/iotransfer/virtual/virtual_transfer.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#endif

BEGIN_TRANSFER_NAMESPACE

ITransfer::ITransfer() {}

ITransfer::~ITransfer() {}
int ITransfer::SendWithParam(const std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param) {
  return -1;
}

int ITransfer::RecvWithParam(std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param, int tmo_ms) {
  return -1;
}

ITransfer* CreateTransfer(const char* params) {
  // 解析参数到MAP
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(params, ";", "=", maps);

  // 定位通讯参数
  auto pos_transfer = maps.find("transfer");
  if (pos_transfer == maps.end()) {
    return nullptr;
  }

  // 根据通信方式及参数创建具体的通信方式
  ITransfer* ptr = nullptr;
  try {
    Debug("create transfer params:{}", params);
    if (maps["timeout"].empty()) {
      maps["timeout"] = "1000";  // ms
    }
    if (pos_transfer->second == "TcpTransfer") {
      Debug("create  tcp transfer");
      if (maps["ip"].empty() || maps["port"].empty() || maps["timeout"].empty()) {
        Error("create transfer failed , transfer params are wrong :{}", params);
        return nullptr;
      }

      ptr = new TcpTransfer(maps["ip"].c_str(), atoi(maps["port"].c_str()), atoi(maps["timeout"].c_str()));
    } else if (pos_transfer->second == "TcpServerTransfer") {
      // com端口通信的参数字符串
      //"transfer=ComTransfer;com=/dev/ttyUSB4;baudrate=9600;
      // addr=01;parity=None;databits=8;stopbits=1;flow_control=None;timeout=1000"
      Debug("create tcpServer transfer");
      if (maps["port"].empty() || maps["timeout"].empty()) {
        Error("create tcpServer transfer failed , transfer params are wrong :{}", params);
        return nullptr;
      }
      ptr = new TcpServerTransfer(atoi(maps["port"].c_str()), atoi(maps["timeout"].c_str()));
    } else if (pos_transfer->second == "ComTransfer") {
      // com端口通信的参数字符串
      //"transfer=ComTransfer;com=/dev/ttyUSB4;baudrate=9600;
      // addr=01;parity=None;databits=8;stopbits=1;flow_control=None;timeout=1000"
      Debug("create com transfer");
      //
      if (maps["com"].empty() || maps["timeout"].empty()) {
        if (maps["com"].empty()) {
          maps["com"] = "dummyCom";
          Error("create transfer error , com is empty:{}", params);
        } else {
          Error("create transfer failed , transfer params are wrong :{}",
                params);
          return nullptr;
        }
      }
      if (maps.find("baudrate") != maps.end()) {
        std::string dataBit = maps["databits"];
        if (dataBit.empty()) {
          maps["databits"] = "8";
        }
        std::string stopBit = maps["stopbits"];
        // stopbits" value="1,1.5,2"
        if (stopBit == "1.5") {
          maps["stopbits"] = "3";
        } else if (stopBit.empty()) {
          maps["stopbits"] = "1";
        }

        //"parity" value="None:无校验,Even:偶校验,Odd:奇校验,Mark:1检验,Space:0检验"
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
        } else {
          maps["parity"] = "0";
        }

        //"flow_control" value="None,RTS/CTS,XON/XOFF,DTR/DSR"
        std::string flow_con = maps["flow_control"];
        if ((flow_con == "None") || (flow_con.empty()) || (flow_con == "DTR/DSR")) {
          maps["flow_control"] = "0";
        } else if (flow_con == "RTS/CTS") {
          maps["flow_control"] = "2";
        } else if (flow_con == "XON/XOFF") {
          maps["flow_control"] = "1";
        }
        ptr = new ComTransfer(maps["com"], stoi(maps["baudrate"]), stoi(maps["parity"]), maps["addr"], stoi(maps["databits"]), stoi(maps["stopbits"]),
                              stoi(maps["flow_control"]), stoi(maps["timeout"]));
      } else {
        //采集不设置串口参数
        ptr = new ComTransfer(maps["com"], stoi(maps["timeout"]));
      }

    } else if (pos_transfer->second == "UdpTransfer") {
      Debug("create  udp transfer");
      if (maps["ip"].empty() || maps["port"].empty() || maps["timeout"].empty()) {
        Error("create transfer failed , transfer params are wrong :{}", params);
        return nullptr;
      }
      ptr = new UdpTransfer(maps["ip"].c_str(), atoi(maps["port"].c_str()), atoi(maps["timeout"].c_str()));
    } else if (pos_transfer->second == "UdpServerTransfer") {
      Debug("create udp server transfer");
      if (maps["port"].empty() || maps["timeout"].empty()) {
        Error("create transfer failed , transfer params are wrong :{}", params);
        return nullptr;
      }
      ptr = new UdpServerTransfer(atoi(maps["port"].c_str()),
                                  atoi(maps["timeout"].c_str()));
    } else if (pos_transfer->second == "LuaUdpServerTransfer") {
      Debug("create lua udp server transfer");
      if (maps["port"].empty() || maps["timeout"].empty()) {
        Error("create lua udp server transfer failed, invalid params:{}",
              params);
        return nullptr;
      }
      uint16_t source_port = 0;
      if (!maps["source_port"].empty()) {
        size_t parsed = 0;
        const unsigned long value =
            std::stoul(maps["source_port"], &parsed);
        if (parsed != maps["source_port"].size() || value == 0 ||
            value > 65535) {
          Error("create lua udp server transfer failed, invalid source_port:{}",
                maps["source_port"]);
          return nullptr;
        }
        source_port = static_cast<uint16_t>(value);
      }
      size_t queue_depth = 1000;
      if (!maps["queue_depth"].empty()) {
        size_t parsed = 0;
        const unsigned long value =
            std::stoul(maps["queue_depth"], &parsed);
        if (parsed != maps["queue_depth"].size() || value == 0 ||
            value > 100000) {
          Error("create lua udp server transfer failed, invalid queue_depth:{}",
                maps["queue_depth"]);
          return nullptr;
        }
        queue_depth = static_cast<size_t>(value);
      }
      ptr = new LuaUdpServerTransfer(
          atoi(maps["port"].c_str()), atoi(maps["timeout"].c_str()),
          maps["source_ip"], source_port, queue_depth);
    } else if (pos_transfer->second == "UdpCommonServerTransfer") {
      Debug("create common udp server transfer");
      if (maps["port"].empty() || maps["timeout"].empty()) {
        Error("create transfer failed , transfer params are wrong :{}", params);
        return nullptr;
      }
      ptr = new UdpCommonServerTransfer(atoi(maps["port"].c_str()), atoi(maps["timeout"].c_str()));
    } else if (pos_transfer->second == "DefaultTransfer") {
      ptr = new VirtualTransfer();
    } else {
      Error("creat transfer failed, no support transfer: {}!", params);
    }
    return ptr;
  } catch (const std::exception& e) {
    Error("creat transfer failed! {} ,transfer:", e.what(), pos_transfer->second);
    return nullptr;
  }
}

void Destory(ITransfer* transfer) { delete transfer; }

std::string GetTransferVersion() { return kTransferVersion; }

END_TRANSFER_NAMESPACE

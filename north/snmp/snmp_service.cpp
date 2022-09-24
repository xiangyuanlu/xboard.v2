#include "snmp_service.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <string>

using namespace std;

namespace xbrother {
namespace xboard {
void SnmpService::Init(std::string params) {
  std::map<std::string_view, std::string_view> paramKV =
      absl::StrSplit(params, absl::ByAnyChar(";="));
  // "port:162;community:public"
  auto port_str_view = paramKV["port"];
  auto comminuty = paramKV["comminuty"];
  std::string port_str = {port_str_view.begin(), port_str_view.end()};
  int port = std::stoi(port_str);
  lastNorthTime = 0;
  // TODO
}

int SnmpService::Update(std::string params) {
  Stop();
  Init(params);
  Start();
}

bool SnmpService::Start() {
  if (m_bRunFlag) {
    return true;
  }
  m_bRunFlag = true;
  if (!startServer()) {
    m_bRunFlag = false;
    return false;
  }
  // oid_manager::GetInstance();
  thread tm(&SnmpService::CheckAndProcess, this);
  m_threadCheckAndProcess.swap(tm);
  return true;
}

int SnmpService::Stop() {
  if (!m_bRunFlag) {
    return 0;
  }
  m_bRunFlag = false;
  stopServer();
  m_threadCheckAndProcess.join();

  return 0;
}

void SnmpService::CheckAndProcess() {
  fd_set rfds, wfds;
  struct timeval tv_sleep;
  tv_sleep.tv_sec = 3;
  tv_sleep.tv_usec = 0;
  while (m_bRunFlag) {
    FD_ZERO(&rfds);
    FD_ZERO(&wfds);
    FD_SET(m_fdUdpSocket, &rfds);
    // tv_sleep.tv_sec = m_argSnmp.Timeout;
    tv_sleep.tv_usec = 0;
    if (select(m_fdUdpSocket + 1, &rfds, &wfds, nullptr, &tv_sleep) == -1) {
      if (!m_bRunFlag) {
        break;
      }
      //            SPDLOG_ERROR("snmp udp socket error");
      exit(2);
    }
    if (FD_ISSET(m_fdUdpSocket, &rfds)) {
      handleReq();
    }
  }
}

void SnmpService::handleReq() {
  ssize_t rv;
  struct sockaddr_in client_addr;
  socklen_t socklen;
  std::vector<cbyte> recv_buf;
  std::vector<cbyte> send_buf;
  recv_buf.resize(64 * 1024);
  socklen = sizeof(client_addr);

  rv = recvfrom(m_fdUdpSocket, recv_buf.data(), recv_buf.size(), 0,
                (struct sockaddr *)&client_addr, &socklen);
  if (rv < 1) {
    //        SPDLOG_ERROR("snmp recv error");
    return;
  }

  lastNorthTime = std::time(nullptr);
  //***********如下代码描述了解析流程,具体
  // snmp 的库来解析buffer.
  //   SnmpMessage snmpmsg;
  //   int st_msg = snmpmsg.load(buffer, size);
  //   Pdu pdu;  // construct a Pdu object
  //   snmp_version version;
  //   OctetStr community;
  //   int st_pdu = snmpmsg.unload(pdu, community, version);
  //   //如果收到的包解析错误
  //   if (st_msg != SNMP_CLASS_SUCCESS || st_pdu != SNMP_CLASS_SUCCESS ||
  //       0 >= pdu_count) {
  //   } else {
  //     for (int i = 0; i < pdu.get_vb_count(); i++) {
  //       pdu.get_vb(vb, i);
  //       Oid oid_rsp;
  //       vb.get_oid(oid_rsp);
  //       auto oid = oid_rsp.get_printable();
  //     }
  //   }
  //   val = oid_manager.get_value(oid);
  //   BuildResponse();
  //   sendto();
}

bool SnmpService::startServer() {
  //初始化socket
  struct sockaddr_in server_addr;
  m_fdUdpSocket = socket(AF_INET, SOCK_DGRAM, 0);
  if (m_fdUdpSocket == -1) {
    return false;
  }
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(161);
  if (bind(m_fdUdpSocket, (struct sockaddr *)&server_addr,
           sizeof(server_addr)) == -1) {
    return false;
  }

  return true;
}

void SnmpService::stopServer() {
  if (m_fdUdpSocket != -1) {
    close(m_fdUdpSocket);
    m_fdUdpSocket = -1;
  }
}

}  // namespace xboard
}  // namespace xbrother
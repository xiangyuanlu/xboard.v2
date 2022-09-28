#include "snmp_service.h"

#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

using namespace Snmp_pp;
namespace xbrother {
namespace xboard {

SnmpService::SnmpService() {
  m_bRunFlag = false;
  lastNorthTime = 0;
}

bool SnmpService::Load(char version, const SnmpOptionV12 &option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  switch (version) {
    case '1':
      m_version = version1;
      break;
    case '2':
      m_version = version2c;
      break;
      //暂不支持V3
    // case '3':
    //   m_version = version3;
    //   break;
    default:
      return false;
  }
  m_option = option;
  return Start();
}

bool SnmpService::Start() {
  if (m_bRunFlag) {
    return true;
  }
  m_bRunFlag = true;
  if (!StartServer()) {
    m_bRunFlag = false;
    return false;
  }
  // oid_manager::GetInstance();
  std::thread tm(&SnmpService::CheckAndProcess, this);
  m_threadCheckAndProcess.swap(tm);
  return true;
}

bool SnmpService::Stop() {
  if (!m_bRunFlag) {
    return true;
  }
  m_bRunFlag = false;
  StopServer();
  m_threadCheckAndProcess.join();

  return true;
}

bool SnmpService::StartServer() {
  //初始化socket
  struct sockaddr_in server_addr;
  m_fdUdpSocket = socket(AF_INET, SOCK_DGRAM, 0);
  if (m_fdUdpSocket == -1) {
    return false;
  }
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(1610);
  if (bind(m_fdUdpSocket, (struct sockaddr *)&server_addr,
           sizeof(server_addr)) == -1) {
    return false;
  }

  return true;
}

void SnmpService::StopServer() {
  if (m_fdUdpSocket != -1) {
    close(m_fdUdpSocket);
    m_fdUdpSocket = -1;
  }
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
      HandleReq();
    }
  }
}

//处理收到的包
void SnmpService::HandleReq() {
  ssize_t rv;
  struct sockaddr_in client_addr;
  socklen_t socklen = sizeof(client_addr);
  std::vector<unsigned char> recv_buf;
  std::vector<unsigned char> send_buf;
  recv_buf.resize(64 * 1024);

  rv = recvfrom(m_fdUdpSocket, recv_buf.data(), recv_buf.size(), 0,
                (struct sockaddr *)&client_addr, &socklen);
  if (rv < 1) return;  //收包错误
  //解析收包
  SnmpMessage snmpmsg;
  if (snmpmsg.load(recv_buf.data(), rv) != SNMP_CLASS_SUCCESS)
    return;  //加载数据包错误
  Pdu pdu;
  snmp_version version;
  OctetStr community;
  if (snmpmsg.unload(pdu, community, version) != SNMP_CLASS_SUCCESS ||
      version != m_version)
    return;  //解包错误和版本错误
  if (sNMP_PDU_SET == pdu.get_type()) {
    if (0 != strcmp((char *)community.data(), m_option.writeCommunityKey))
      return;
  } else {
    if (0 != strcmp((char *)community.data(), m_option.readCommunityKey))
      return;
  }  // 团体字错误
  if (pdu.get_vb_count() > 0) {
    BuildResponse(pdu);
  }
  // lastNorthTime = std::time(nullptr);
  // if(version!=m_version || )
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

SnmpMessage SnmpService::ParseMessage(std::vector<unsigned char> &buff) {}

SnmpMessage SnmpService::BuildResponse(Pdu &pdu) {
  Vb vb;
  for (int i = 0, n = pdu.get_vb_count(); i < n; ++i) {
    pdu.get_vb(vb, i);
    auto val_str = vb.get_printable_value();  // value
    Oid oid_rsp;
    vb.get_oid(oid_rsp);
    auto oid = oid_rsp.get_printable();  // key
  }
}

}  // namespace xboard
}  // namespace xbrother
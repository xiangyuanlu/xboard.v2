#include "snmp_service.h"

#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "mib_manager.h"
#include "pkg/util/log/log.h"
#include "snmp_pp/snmpmsg.h"

using namespace Snmp_pp;
namespace xbrother {
namespace xboard {

SnmpService::SnmpService() {
  controlFunc = nullptr;
  m_bRunFlag = false;
  m_fdUdpSocket = 0;
  lastNorthTime = 0;
}

bool SnmpService::Init(ControlCallFunc callfunc, int processThreadNum) {
  controlFunc = callfunc;
  //采集器不支持多线程并发
  // m_processThreadPool = std::make_unique<ThreadPool>(processThreadNum);
  return true;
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
  m_pollThread.swap(tm);
  return true;
}

bool SnmpService::Stop() {
  if (!m_bRunFlag) {
    return true;
  }
  m_bRunFlag = false;
  StopServer();
  m_pollThread.join();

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
  server_addr.sin_port = htons(m_option.port);
  if (bind(m_fdUdpSocket, (struct sockaddr *)&server_addr,
           sizeof(server_addr)) == -1) {
    Error("snmp server fd {} listening at port: {} error", m_fdUdpSocket,
          m_option.port);
    return false;
  }
  Info("snmp server fd {} listening at port: {}", m_fdUdpSocket, m_option.port);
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
      Error("snmp udp socket error");
      exit(2);
    }
    if (FD_ISSET(m_fdUdpSocket, &rfds)) {
      // m_processThreadPool->enqueue(&SnmpService::HandleReq, this);
      HandleReq();
    }
  }
}

//处理收到的包
void SnmpService::HandleReq() {
  //无法处理任何请求
  if (MibManager::GetInstance()->Empty()) {
    Error("mib resource empty!");
    return;
  }
  ssize_t rv;
  struct sockaddr_in client_addr;
  socklen_t socklen = sizeof(client_addr);
  std::vector<unsigned char> recv_buf;
  recv_buf.resize(64 * 1024);

  rv = recvfrom(m_fdUdpSocket, recv_buf.data(), recv_buf.size(), 0,
                (struct sockaddr *)&client_addr, &socklen);
  if (rv < 1) {
    Error("receive data error!");
    return;
  }  //收包错误
  //解析收包
  SnmpMessage snmpReqMsg;
  if (snmpReqMsg.load(recv_buf.data(), rv) != SNMP_CLASS_SUCCESS) {
    Error("parse data error!");
    return;
  }  //加载数据包错误
  Pdu pdu;
  snmp_version version;
  OctetStr community;
  if (snmpReqMsg.unload(pdu, community, version) != SNMP_CLASS_SUCCESS ||
      version != m_version) {
    Error("load data error!");
    return;
  }  //解包错误和版本错误
  auto pduType = pdu.get_type();
  if (sNMP_PDU_SET == pduType) {
    if (0 != strcmp((char *)community.data(), m_option.writeCommunityKey)) {
      Error("write community error! we use:{} while yours:{}",
            m_option.writeCommunityKey, community.data());
      return;
    }
  } else {
    if (0 != strcmp((char *)community.data(), m_option.readCommunityKey)) {
      Error("read community error! we use:{} while yours:{}",
            m_option.readCommunityKey, community.data());
      return;
    }
  }  // 团体字错误
  if (pdu.get_vb_count() > 0) {
    BuildResponse(pdu, pduType);
  }
  SnmpMessage snmpRspMsg;
  if (snmpRspMsg.load(pdu, community, version) != SNMP_CLASS_SUCCESS) return;
  sendto(m_fdUdpSocket, snmpRspMsg.data(), snmpRspMsg.len(), MSG_DONTWAIT,
         (struct sockaddr *)&client_addr, socklen);
}

void SnmpService::BuildResponse(Pdu &pdu, unsigned short _mode) {
  pdu.set_type(sNMP_PDU_RESPONSE);
  switch (_mode) {
    case sNMP_PDU_SET: {
      for (int i = 0, n = pdu.get_vb_count(); i < n; ++i) {
        Vb vb;
        if (!pdu.get_vb(vb, i)) continue;
        Oid oid_req;
        vb.get_oid(oid_req);
        auto oid = oid_req.get_printable();
        //检查是否存在rid
        auto rid = MibManager::GetInstance()->GetWriteRID(oid);
        if (rid == MibManager::GetInstance()->GetMIbArguments().unknownRid) {
          pdu.set_error_index(i);
          pdu.set_error_status(SNMP_ERROR_NO_SUCH_NAME);
          return;
        }
        auto val = vb.get_printable_value();
        // TODO对失败原因分类
        if (controlFunc(rid, val) != 0) {
          //控制命令失败
          pdu.set_error_index(i);
          pdu.set_error_status(SNMP_ERROR_GENERAL_VB_ERR);
          return;
        }
        //读写变量的更新交由系统处理
        pdu.set_vb(vb, i);
      }
    } break;
    case sNMP_PDU_GET: {
      for (int i = 0, n = pdu.get_vb_count(); i < n; ++i) {
        Vb vb;
        if (!pdu.get_vb(vb, i)) continue;
        Oid oid_req;
        vb.get_oid(oid_req);
        auto oid = oid_req.get_printable();
        //检查是否存在oid
        if (!MibManager::GetInstance()->ExistOID(oid)) {
          pdu.set_error_index(i);
          pdu.set_error_status(SNMP_ERROR_NO_SUCH_NAME);
          return;
        }
        auto _variant = MibManager::GetInstance()->GetValue(oid);
        if (0 == _variant.index()) {
          //类型为int时一定是正常值
          auto val = std::get<int>(_variant);
          vb.set_value(val);
        } else {
          auto val = std::get<std::string>(_variant);
          //值错误,可能是读取了一个只写的值
          if (MibManager::GetInstance()->GetMIbArguments().unknownErrorValue ==
              val) {
            pdu.set_error_index(i);
            pdu.set_error_status(SNMP_ERROR_GENERAL_VB_ERR);
            return;
          }
          auto cstr = val.c_str();
          vb.set_value(cstr);
        }
        // vb.set_value(val_str);
        pdu.set_vb(vb, i);
      }
    } break;
    case sNMP_PDU_GETNEXT: {
      for (int i = 0, n = pdu.get_vb_count(); i < n; ++i) {
        Vb vb;
        if (!pdu.get_vb(vb, i)) continue;
        Oid oid_req;
        vb.get_oid(oid_req);
        auto oid = oid_req.get_printable();
        // get next 不需要检查oid
        auto oidNext = MibManager::GetInstance()->GetNextOID(oid);
        auto _variant = MibManager::GetInstance()->GetValue(oidNext);
        if (0 == _variant.index()) {
          //类型为int时一定是正常值
          auto val = std::get<int>(_variant);
          vb.set_value(val);
        } else {
          auto val = std::get<std::string>(_variant);
          //值错误,可能是读取了一个只写的值
          if (MibManager::GetInstance()->GetMIbArguments().unknownErrorValue ==
              val) {
            pdu.set_error_index(i);
            pdu.set_error_status(SNMP_ERROR_GENERAL_VB_ERR);
            return;
          }
          vb.set_oid(Oid(oidNext.c_str()));
          vb.set_value(val.c_str());
        }
        // vb.set_value(val_str);
        pdu.set_vb(vb, i);
      }
    } break;
    default:
      break;
  }

  pdu.set_error_index(0);
  pdu.set_error_status(SNMP_ERROR_SUCCESS);
}

}  // namespace xboard
}  // namespace xbrother
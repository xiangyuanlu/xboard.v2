#include "snmp_service.h"

#include <netinet/in.h>
#include <robin_hood.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "pkg/error/error_code.h"
#include "snmp_center.h"
#include "snmp_pp/snmpmsg.h"

namespace xbrother {
namespace xboard {

using namespace Snmp_pp;

ModbusService::ModbusService() {
  controlFunc = nullptr;
  m_bRunFlag = false;
  m_fdUdpSocket = -1;
  m_checkExpired = false;
}

bool ModbusService::Init(ControlCallFunc callfunc) {
  controlFunc = callfunc;
  return true;
}

//更新配置，配置正确性在外部保证；返回是否需要重启服务
bool ModbusService::UpdateOption(const SnmpOption &option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  //暂不支持v3版本
  // if (option.version == Snmp_pp::version3) return false;
  bool res = m_option.port != option.port;
  m_option = option;
  //服务可能被异常关闭
  return res || !m_bRunFlag;
}

int ModbusService::Start() {
  if (m_bRunFlag) Stop();
  int ret = StartServer();
  if (ret != SUCCESS_X) {
    m_bRunFlag = false;
    return ret;
  }
  m_bRunFlag = true;
  std::thread tm(&ModbusService::CheckAndProcess, this);
  m_pollThread.swap(tm);
  return SUCCESS_X;
}

void ModbusService::Stop() {
  m_bRunFlag = false;
  StopServer();
  clientOIDInfo.clear();
  if (m_pollThread.joinable()) m_pollThread.join();
}

int ModbusService::StartServer() {
  //初始化socket
  struct sockaddr_in server_addr;
  m_fdUdpSocket = socket(AF_INET, SOCK_DGRAM, 0);
  if (m_fdUdpSocket == -1) {
    Error("snmp server create socket error");
    return NORTH_CREATE_SOCKET_ERROR;
  }
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(m_option.port);
  if (bind(m_fdUdpSocket, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
    Error("snmp server fd {} listening at port: {} error", m_fdUdpSocket, m_option.port);
    return NORTH_BIND_PORT_ERROR;
  }
  Info("snmp server fd {} listening at port: {}", m_fdUdpSocket, m_option.port);
  return SUCCESS_X;
}

void ModbusService::StopServer() {
  if (m_fdUdpSocket != -1) {
    //关闭文件
    close(m_fdUdpSocket);
    m_fdUdpSocket = -1;
  }
}

void ModbusService::CheckAndProcess() {
  pthread_setname_np(pthread_self(), "snmp_socket");
  fd_set rfds;
  struct timeval tv_sleep;

  while (m_bRunFlag) {
    FD_ZERO(&rfds);
    FD_SET(m_fdUdpSocket, &rfds);
    tv_sleep.tv_sec = 1;
    tv_sleep.tv_usec = 0;
    //非阻塞型,否则无法关闭socket
    if (select(m_fdUdpSocket + 1, &rfds, nullptr, nullptr, &tv_sleep) == -1) {
      if (!m_bRunFlag) {
        Info("snmp stop server, close udp socket");
        break;
      }
      Error("snmp udp socket close unexpectedly!");
      exit(2);
    }
    if (!m_bRunFlag) {
      //手动关闭socket
      Info("snmp stop server, close udp socket");
      break;
    }
    if (SnmpCenter::GetInstance().GetMibManager()->Empty()) {
      //无法处理任何请求
      Info("mib resource empty! waiting resource...");
      SnmpCenter::GetInstance().GetMibManager()->WaitResource();
      //仍然为空或提前退出
      if (SnmpCenter::GetInstance().GetMibManager()->Empty()) {
        Error("no mib resource until snmp server exit!");
        m_bRunFlag = false;
        StopServer();
        break;
      }
    }
    CheckExpired();
    if (FD_ISSET(m_fdUdpSocket, &rfds)) {
      // m_processThreadPool->enqueue(&ModbusService::HandleReq, this);
      HandleReq();
    }
  }
}

void ModbusService::CheckExpired() {
  //单线程，不需要考虑同步问题
  if (clientOIDInfo.empty() || !m_checkExpired) return;
  //考虑到客户端有采集间隔，调用频率不高(例如每秒一次)
  auto currentTime = std::time(nullptr);
  auto oidInfo = clientOIDInfo.begin();
  while (oidInfo != clientOIDInfo.end()) {
    if (oidInfo->second.nextExpiredTime >= currentTime) {
      ++oidInfo;
      continue;
    }
    //超时，直接删除
    oidInfo = clientOIDInfo.erase(oidInfo);
  }
}

//处理收到的包
void ModbusService::HandleReq() {
  ssize_t rv;
  struct sockaddr_in client_addr;
  socklen_t socklen = sizeof(client_addr);
  std::vector<unsigned char> recv_buf;
  recv_buf.resize(MAX_SNMP_PACKET);

  rv = recvfrom(m_fdUdpSocket, recv_buf.data(), MAX_SNMP_PACKET, 0, (struct sockaddr *)&client_addr, &socklen);
  if (rv < 1) {
    //收包错误
    Error("snmp receive data error!");
    return;
  }
  //解析收包
  SnmpMessage snmpReqMsg;
  int ret = snmpReqMsg.load(recv_buf.data(), rv);
  if (ret != SNMP_CLASS_SUCCESS) {
    //加载数据包错误
    Info("snmp parse data error! err_code: {}", ret);
    return;
  }
  Pdu pdu;
  snmp_version version;
  OctetStr community;
  ret = snmpReqMsg.unload(pdu, community, version);
  if (ret != SNMP_CLASS_SUCCESS) {
    //解包错误和版本错误
    Info("snmp load data error! err_code: {}", ret);
    return;
  }
  if (version != m_option.version) {
    Info("snmp get different version: we use: {}, but yours:{}", m_option.version, version);
    return;
  }
  auto pduType = pdu.get_type();
  //校验团体名
  if (sNMP_PDU_SET == pduType) {
    if (community != m_option.writeCommunityKey) {
      Info("snmp write community error! we use:{}, but yours:{}", m_option.writeCommunityKey.data(), community.data());
      return;
    }
  } else {
    if (community != m_option.readCommunityKey) {
      Info("snmp read community error! we use:{}, but yours:{}", m_option.readCommunityKey.data(), community.data());
      return;
    }
  }
  if (pdu.get_vb_count() <= 0) {
    Info("snmp get empty pdu!");
    return;
  }
  pdu.set_type(sNMP_PDU_RESPONSE);
  switch (pduType) {
    case sNMP_PDU_SET:
      BuildSet(pdu);
      break;
    case sNMP_PDU_GET:
      BuildGet(pdu);
      break;
    case sNMP_PDU_GETNEXT:
      BuildGetNext(pdu, client_addr.sin_addr.s_addr);
      break;
    default:
      Info("snmp get not support PDU type:{}!", pduType);
      return;
  }
  SnmpMessage snmpRspMsg;
  // 组包返回
  ret = snmpRspMsg.load(pdu, community, version);
  if (ret != SNMP_CLASS_SUCCESS) {
    Error("snmp build response data error! err_code: {}", ret);
    return;
  }
  if (sendto(m_fdUdpSocket, snmpRspMsg.data(), snmpRspMsg.len(), MSG_DONTWAIT, (struct sockaddr *)&client_addr,
             socklen) == -1) {
    Error("snmp sendto socket fd: {} error!", m_fdUdpSocket);
  }
}

void ModbusService::BuildSet(Snmp_pp::Pdu &pdu) {
  Vb vb;
  Oid oid_req;
  const char *reqOID;
  for (int i = 0, n = pdu.get_vb_count(); i < n; ++i) {
    if (!pdu.get_vb(vb, i)) continue;

    vb.get_oid(oid_req);
    reqOID = oid_req.get_printable();
    //检查并获取rid
    std::string rid = "";
    if (!SnmpCenter::GetInstance().GetMibManager()->GetWriteRID(reqOID, rid)) {
      pdu.set_error_index(i);
      pdu.set_error_status(SNMP_ERROR_NO_SUCH_NAME);
      return;
    }
    // TODO对失败原因分类
    if (controlFunc(rid, vb.get_printable_value()) != 0) {
      //控制命令失败
      pdu.set_error_index(i);
      pdu.set_error_status(SNMP_ERROR_GENERAL_VB_ERR);
      return;
    }
    //读写变量的更新交由系统处理
    pdu.set_vb(vb, i);
  }
  pdu.set_error_index(0);
  pdu.set_error_status(SNMP_ERROR_SUCCESS);
}

void ModbusService::BuildGet(Snmp_pp::Pdu &pdu) {
  Vb vb;
  Oid oid_req;
  std::variant<int, std::string> currValue;

  for (int i = 0, n = pdu.get_vb_count(); i < n; ++i) {
    if (!pdu.get_vb(vb, i)) continue;
    vb.get_oid(oid_req);
    //检查是否存在oid
    if (!SnmpCenter::GetInstance().GetMibManager()->GetValue(oid_req.get_printable(), currValue)) {
      pdu.set_error_index(i);
      pdu.set_error_status(SNMP_ERROR_NO_SUCH_NAME);
      return;
    }
    if (0 == currValue.index()) {
      //类型为int时一定是正常值
      vb.set_value(std::get<int>(currValue));
    } else {
      // string可能是异常值，上报
      vb.set_value(std::get<std::string>(currValue).c_str());
    }
    pdu.set_vb(vb, i);
  }
  pdu.set_error_index(0);
  pdu.set_error_status(SNMP_ERROR_SUCCESS);
}

void ModbusService::BuildGetNext(Snmp_pp::Pdu &pdu, uint32_t addr) {
  //控制只更新一次next标识
  bool firstNextReq = true;
  if (m_checkExpired) {
    //更新标识过期时间
    clientOIDInfo[addr].nextExpiredTime = m_cfg->serviceConf.expiredTime + std::time(nullptr);
  }

  Vb vb;
  Oid oid_req;
  const char *reqOID;
  robin_hood::unordered_map<std::string, MibValue>::iterator valueNextIt;

  for (int i = 0, n = pdu.get_vb_count(); i < n; ++i) {
    if (!pdu.get_vb(vb, i)) continue;
    vb.get_oid(oid_req);
    reqOID = oid_req.get_printable();
    // get next 不需要检查oid
    valueNextIt = SnmpCenter::GetInstance().GetMibManager()->GetNextIt(reqOID);
    // next结束逻辑：next到了起点
    //到起点，直接返回
    if (clientOIDInfo[addr].originOID == valueNextIt->first) {
      vb.set_syntax(sNMP_SYNTAX_ENDOFMIBVIEW);
      pdu.set_vb(vb, i);
      continue;
    }
    //第一次next、第一个pdu、不是连续的next，重置origin
    if (firstNextReq && reqOID != clientOIDInfo[addr].lastOID) {
      clientOIDInfo[addr].originOID = valueNextIt->first;
      firstNextReq = false;
    }

    vb.set_oid(Oid(valueNextIt->first.c_str()));
    auto _variant = SnmpCenter::GetInstance().GetMibManager()->GetValue(valueNextIt);
    if (0 == _variant.index()) {
      //类型为int时一定是正常值
      vb.set_value(std::get<int>(_variant));
    } else {
      // string可能是异常值，上报
      vb.set_value(std::get<std::string>(_variant).c_str());
    }
    pdu.set_vb(vb, i);
  }
  // lastOID是最后一个vb返回的oid
  clientOIDInfo[addr].lastOID = valueNextIt->first;
  pdu.set_error_index(0);
  pdu.set_error_status(SNMP_ERROR_SUCCESS);
}

}  // namespace xboard
}  // namespace xbrother
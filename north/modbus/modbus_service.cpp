#include "modbus_service.h"

#include <netinet/in.h>
#include <robin_hood.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "modbus_center.h"
#include "pkg/error/error_code.h"
#include "third_party/handy/handy/handy.h"

namespace xbrother {
namespace xboard {

enum ModbusFuncCode {
  ReadCoils = 0x01,              // 读取线圈寄存器
  ReadDiscreteInputs = 0x02,     // 读取离散输入寄存器
  ReadHoldingRegisters = 0x03,   // 读取保持寄存器
  ReadInputRegisters = 0x04,     // 读取输入寄存器
  WriteSingleCoil = 0x05,        // 写单个线圈寄存器
  WriteSingleRegister = 0x06,    // 写单个保持寄存器
  WriteMultipleCoils = 0x0F,     // 写多个线圈寄存器
  WriteMultipleRegisters = 0x10  // 写多个保持寄存器
};

ModbusService::ModbusService() {
  controlFunc = nullptr;
  m_bRunFlag = false;
  m_modbusSocket = -1;
  m_checkExpired = false;
}

bool ModbusService::Init(ControlCallFunc callfunc,
                         const std::shared_ptr<ModbusConf> &cfg) {
  controlFunc = callfunc;
  return true;
}

//更新配置，配置正确性在外部保证；返回是否需要重启服务
bool ModbusService::UpdateOption(const ModbusOption &option) {
  std::lock_guard<std::mutex> lock(m_mutex);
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
  std::thread tm(&ModbusService::modbusServerPoll, this);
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
  m_ctx = modbus_new_tcp(NULL, m_option.port);
  m_mb_mapping =
      modbus_mapping_new(MODBUS_MAX_READ_BITS, 0, MODBUS_MAX_READ_REGISTERS, 0);
  if (m_mb_mapping == NULL) {
    fprintf(stderr, "Failed to allocate the mapping: %s\n",
            modbus_strerror(errno));
    modbus_free(m_ctx);
    return -1;
  }
  m_modbusSocket = modbus_tcp_listen(m_ctx, 5);
  if (m_modbusSocket == -1) {
    modbus_free(m_ctx);
    return -1;
  }

  Info("modbus server fd {} listening at port: {}", m_modbusSocket,
       m_option.port);
  return SUCCESS_X;
}

void ModbusService::StopServer() {
  if (m_modbusSocket != -1) {
    //关闭文件
    close(m_modbusSocket);
    m_modbusSocket = -1;
  }
}

void ModbusService::modbusServerPoll() {
  pthread_setname_np(pthread_self(), "modbus_tcp_server");
  struct timeval tv_sleep;

  fd_set setfds;
  fd_set rfds;
  int fdmax;
  int master_socket;
  int rc;
  uint8_t query[MODBUS_TCP_MAX_ADU_LENGTH];

  FD_ZERO(&setfds);
  FD_SET(m_modbusSocket, &setfds);

  fdmax = m_modbusSocket;

  while (m_bRunFlag) {
    tv_sleep.tv_sec = 1;
    tv_sleep.tv_usec = 0;

    rfds = setfds;

    //非阻塞型,否则无法关闭socket
    if (select(fdmax + 1, &setfds, nullptr, nullptr, &tv_sleep) == -1) {
      if (!m_bRunFlag) {
        Info("modbus stop server, close udp socket");
        break;
      }
      Error("modbus udp socket close unexpectedly!");
      exit(2);
    }
    if (!m_bRunFlag) {
      //手动关闭socket
      Info("modbus stop server, close udp socket");
      break;
    }
    CheckExpired();

    for (master_socket = 0; master_socket <= fdmax; ++master_socket) {
      if (!FD_ISSET(master_socket, &setfds)) {
        continue;
      }

      if (master_socket == m_modbusSocket) {
        socklen_t addrlen;
        struct sockaddr_in clientaddr;
        int newfd;

        /* Handle new connections */
        addrlen = sizeof(clientaddr);
        memset(&clientaddr, 0, sizeof(clientaddr));
        newfd =
            accept(m_modbusSocket, (struct sockaddr *)&clientaddr, &addrlen);
        if (newfd == -1) {
          perror("Server accept() error");
        } else {
          FD_SET(newfd, &setfds);

          if (newfd > fdmax) {
            /* Keep track of the maximum */
            fdmax = newfd;
          }
          printf("New connection from %s:%d on socket %d\n",
                 inet_ntoa(clientaddr.sin_addr), clientaddr.sin_port, newfd);
        }
      } else {
        modbus_set_socket(m_ctx, master_socket);
        rc = modbus_receive(m_ctx, query);
        if (rc > 0) {
          HandleReq(query);
          modbus_reply(m_ctx, query, rc, m_mb_mapping);
        } else if (rc == -1) {
          printf("Connection closed on socket %d\n", master_socket);
          close(master_socket);

          /* Remove from reference set */
          FD_CLR(master_socket, &setfds);

          if (master_socket == fdmax) {
            --fdmax;
          }
        }
      }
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
void ModbusService::HandleReq(const uint8_t *query) {
  ModbusRequest request(query);
  SnmpCenter::GetInstance().GetRegManager()->GetValue(request);
  switch (request.functionCode) {
    case ModbusFuncCode::ReadCoils:
      //获取寄存器值

      break;
    case ModbusFuncCode::ReadDiscreteInputs:
      //获取寄存器值
      break;
    case ModbusFuncCode::ReadHoldingRegisters:
      //获取寄存器值
      break;
    case ModbusFuncCode::ReadInputRegisters:
      //获取寄存器值
      break;
    default:
      break;
  }
}

}  // namespace xboard
}  // namespace xbrother
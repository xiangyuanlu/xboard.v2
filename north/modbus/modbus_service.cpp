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
  if (m_pollThread.joinable()) m_pollThread.join();
}

int ModbusService::StartServer() {
  m_ctx = modbus_new_tcp(NULL, m_option.port);
  if (m_ctx == nullptr) {
    Error("fail to modbus new tcp");
    return -1;
  }
  m_mb_mapping = modbus_mapping_new(MODBUS_MAX_READ_BITS, 100,
                                    MODBUS_MAX_READ_REGISTERS, 100);
  if (m_mb_mapping == NULL) {
    Error("Failed to allocate the mapping: {}", modbus_strerror(errno));
    modbus_free(m_ctx);
    return -1;
  }
  m_modbusSocket = modbus_tcp_listen(m_ctx, 5);
  if (m_modbusSocket == -1) {
    Error("Failed to modbus_tcp_listen: {}", modbus_strerror(errno));
    modbus_mapping_free(m_mb_mapping);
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
    modbus_mapping_free(m_mb_mapping);
    modbus_free(m_ctx);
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
  uint8_t query[MODBUS_TCP_MAX_ADU_LENGTH] = {0};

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
          Error("Server accept() error");
        } else {
          FD_SET(newfd, &setfds);

          if (newfd > fdmax) {
            /* Keep track of the maximum */
            fdmax = newfd;
          }
          Info("New connection from {}:{} on socket {}.",
               inet_ntoa(clientaddr.sin_addr), clientaddr.sin_port, newfd);
        }
      } else {
        modbus_set_socket(m_ctx, master_socket);
        rc = modbus_receive(m_ctx, query);
        if (rc > 0) {
          uint16_t quantity = (query[10] << 8) | query[11];
          if (HandleReq(query)) {
            rc = modbus_reply(m_ctx, query, 2 * quantity, m_mb_mapping);
            if (rc < 0) {
              Error("fail to reply modbus, error code {}.", rc);
            }
          } else {
            rc = modbus_reply_exception(m_ctx, query,
                                        MODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS);
            if (rc < 0) {
              Error("fail to reply exception modbus, error code {}.", rc);
            }
          }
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

//处理收到的包
bool ModbusService::HandleReq(const uint8_t *query) {
  std::array<uint16_t, MODBUS_TCP_MAX_ADU_LENGTH> response;
  memcpy(response.data(), query, MODBUS_TCP_MAX_ADU_LENGTH);
  ModbusRequest request(query);
  if (SnmpCenter::GetInstance().GetRegManager()->GetValue(request, response)) {
    return false;
  }
  switch (request.functionCode) {
    case MODBUS_FC_READ_COILS:
      m_mb_mapping->nb_bits = request.registerCount;
      m_mb_mapping->start_bits = request.startAddress;
      for (std::size_t i = 0; i < request.registerCount; ++i) {
        m_mb_mapping->tab_bits[i] = response[i];
      }
      break;
    case MODBUS_FC_READ_DISCRETE_INPUTS:
      m_mb_mapping->nb_input_bits = request.registerCount;
      m_mb_mapping->start_input_bits = request.startAddress;
      for (std::size_t i = 0; i < request.registerCount; ++i) {
        m_mb_mapping->tab_input_bits[i] = response[i];
      }
      break;
    case MODBUS_FC_READ_HOLDING_REGISTERS:
      m_mb_mapping->nb_input_registers = request.registerCount;
      m_mb_mapping->start_input_registers = request.startAddress;
      for (std::size_t i = 0; i < request.registerCount; ++i) {
        m_mb_mapping->tab_input_registers[i] = response[i];
      }
      break;
    case MODBUS_FC_READ_INPUT_REGISTERS:
      m_mb_mapping->nb_registers = request.registerCount;
      m_mb_mapping->start_registers = request.startAddress;
      for (std::size_t i = 0; i < request.registerCount; ++i) {
        m_mb_mapping->tab_registers[i] = response[i];
      }
      break;
    default:
      break;
  }
  return true;
}

}  // namespace xboard
}  // namespace xbrother
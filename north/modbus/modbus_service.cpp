#include "modbus_service.h"

#include <netinet/in.h>
#include <robin_hood.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "modbus_center.h"
#include "pkg/error/error_code.h"
#include "reg_manager.h"
#include "third_party/handy/handy/handy.h"

namespace xbrother {
namespace xboard {

ModbusService::ModbusService() {
  controlFunc = nullptr;
  m_bRunFlag = false;
  m_modbusSocket = -1;
}

bool ModbusService::Init(const ControlCallFunc &callfunc) {
  controlFunc = callfunc;
  return true;
}

//更新配置，配置正确性在外部保证；返回是否需要重启服务
bool ModbusService::UpdateOption(const ModbusOption &option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  bool res =
      (m_option.port != option.port) || (m_option.connNum != option.connNum);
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
  try {
    m_ctx = modbus_new_tcp("0.0.0.0", m_option.port);
    if (m_ctx == nullptr) {
      Error("fail to modbus new tcp");
      return -1;
    }

    m_modbusSocket = modbus_tcp_listen(m_ctx, m_option.connNum);
    if (m_modbusSocket == -1) {
      Error("Failed to modbus_tcp_listen: {}", modbus_strerror(errno));
      modbus_free(m_ctx);
      return -1;
    }
  } catch (const std::exception &e) {
    Error("init modbus tcp catch exception: {}", e.what());
  }

  Info("modbus server fd {} listening at port: {}, max conn nums {}",
       m_modbusSocket, m_option.port, m_option.connNum);
  return SUCCESS_X;
}

void ModbusService::StopServer() {
  if (m_modbusSocket != -1) {
    //关闭文件
    close(m_modbusSocket);
    m_modbusSocket = -1;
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
  int connNums = 0;
  uint8_t query[MODBUS_TCP_MAX_ADU_LENGTH] = {0};

  FD_ZERO(&setfds);
  FD_SET(m_modbusSocket, &setfds);

  fdmax = m_modbusSocket;

  while (m_bRunFlag) {
    tv_sleep.tv_sec = 1;
    tv_sleep.tv_usec = 0;

    rfds = setfds;

    //非阻塞型,否则无法关闭socket
    if (select(fdmax + 1, &rfds, nullptr, nullptr, &tv_sleep) == -1) {
      if (!m_bRunFlag) {
        Info("modbus stop server, close tcp socket");
        break;
      }
      Error("modbus tcp socket close unexpectedly!");
      continue;
    }
    if (!m_bRunFlag) {
      //手动关闭socket
      Info("modbus stop server, close udp socket");
      break;
    }

    for (master_socket = 0; master_socket <= fdmax; ++master_socket) {
      if (!FD_ISSET(master_socket, &rfds)) {
        continue;
      }

      if (master_socket == m_modbusSocket) {
        socklen_t addrlen;
        struct sockaddr_in clientaddr;
        int newfd;

        /* Handle new connections */
        addrlen = sizeof(clientaddr);
        memset(&clientaddr, 0, sizeof(clientaddr));
        newfd = modbus_tcp_accept(m_ctx, &m_modbusSocket);
        if (newfd == -1) {
          Error("Server accept() error");
        } else {
          if (connNums >= m_option.connNum) {
            Error("Server connect numbers has already max, connect max {}",
                  m_option.connNum);
            close(newfd);
            continue;
          }
          ++connNums;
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
          uint8_t rsp[260];
          memset(rsp, 0, MODBUS_TCP_MAX_ADU_LENGTH);
          int rLen = HandleReq(query, rc, rsp);
          rc = send(m_ctx->s, (const char *)rsp, rLen, MSG_NOSIGNAL);
          if (rc < 0) {
            Error("fail to reply modbus, error code {}.", rc);
          }
        } else if (rc == 0) {
          Info("Connection closed on socket {}", master_socket);
          close(master_socket);
          --connNums;
          /* Remove from reference set */
          FD_CLR(master_socket, &setfds);

          if (master_socket == fdmax) {
            --fdmax;
          }
        } else {
          if (errno == EAGAIN || errno == EWOULDBLOCK) {
            Error(
                "Connection read after while for EAGAIN on socket {}, error "
                "code "
                "{}",
                master_socket, rc);
          } else if (errno == EINTR) {
            Error(
                "Connection read after while for EINTER on socket {}, error "
                "code "
                "{}",
                master_socket, rc);
          } else {
            Error("read error on on socket {}, error code {}, errno {}",
                  master_socket, rc, errno);
            close(master_socket);
            --connNums;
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
}

//处理收到的包
int ModbusService::HandleReq(const uint8_t *req, int msgLen, uint8_t *rsp) {
  Info("receive req---------");
  for (int i = 0; i < msgLen; ++i) {
    Info("{} ", req[i]);
  }
  Info("receive req---------");

  int rsp_length = 0;
  sft_t sft;

  int offset = modbus_get_header_length(m_ctx);
  int slave = req[offset - 1];
  int function = req[offset];
  uint16_t address = (req[offset + 1] << 8) + req[offset + 2];
  Info("offset {} slave {}, function {}, address {}", offset, slave, function,
       address);

  sft.slave = slave;
  sft.function = function;
  sft.t_id = m_ctx->backend->prepare_response_tid(req, &msgLen);

  auto addRespInt32Data = [&](uint32_t i32v, int &regIndex) {
    uint16_t ut[2];
    int len = sizeof(uint16_t) * 2;
    modbus_set_uint32_abcd(i32v, ut);
    memcpy((void *)(rsp + rsp_length), ut, len);
    rsp_length += len;
    regIndex += 2;
  };

  auto addRespFloatData = [&](float fv, int &regIndex) {
    uint16_t ut[2];
    int len = sizeof(uint16_t) * 2;
    modbus_set_float_abcd(fv, ut);
    memcpy((void *)(rsp + rsp_length), ut, len);
    rsp_length += len;
    regIndex += 2;
  };

  switch (function) {
    case MODBUS_FC_READ_HOLDING_REGISTERS: {
      int nb = (req[offset + 3] << 8) + req[offset + 4];  //取寄存器数量
      if (nb < 1 || MODBUS_MAX_READ_REGISTERS < nb) {
        rsp_length =
            ResponseException(&sft, MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE, rsp);
      } else {
        rsp_length = m_ctx->backend->build_response_basis(&sft, rsp);
        rsp[rsp_length++] = nb << 1;
        for (int i = address; i < address + nb; ++i) {
          RegValue val;
          if (ModbusCenter::GetInstance().GetRegManager()->GetValue(i, 0x03,
                                                                    val)) {
            if (val.isInteger) {
              addRespInt32Data(std::stoi(val.value.c_str()), i);
            } else {
              addRespFloatData(std::stof(val.value.c_str()), i);
            }
          } else {
            rsp_length = ResponseException(
                &sft, MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE, rsp);
          }
        }
      }
    } break;
    default:
      rsp_length =
          ResponseException(&sft, MODBUS_EXCEPTION_ILLEGAL_FUNCTION, rsp);
      break;
  }

  rsp_length = m_ctx->backend->send_msg_pre(rsp, rsp_length);
  return rsp_length;
}

int ModbusService::ResponseException(sft_t *sft, int exception_code,
                                     uint8_t *rsp) {
  int rsp_length;

  /* Build exception response */
  sft->function = sft->function + 0x80;
  rsp_length = m_ctx->backend->build_response_basis(sft, rsp);
  rsp[rsp_length++] = exception_code;

  return rsp_length;
}

}  // namespace xboard
}  // namespace xbrother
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
  m_bRunFlag.store(false);
  if (m_pollThread.joinable()) m_pollThread.join();
  StopServer();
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
  m_ctx->debug = 1;
  Info("modbus server fd {} listening at port: {}, max conn nums {}",
       m_modbusSocket, m_option.port, m_option.connNum);
  return SUCCESS_X;
}

void ModbusService::StopServer() {
  if (m_modbusSocket != -1) {
    //关闭文件
    close(m_modbusSocket);
    m_modbusSocket = -1;
    for (auto socket : m_set) {
      if (socket > 0) {
        close(socket);
      }
    }
    modbus_free(m_ctx);
    Info("modbus server has been closed");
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

  while (m_bRunFlag.load()) {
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
          m_set.push_back(newfd);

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

          auto it = std::find_if(
              m_set.begin(), m_set.end(),
              [&](int socket) -> bool { return socket == master_socket; });
          if (it != m_set.end()) {
            m_set.erase(it);
          }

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

            auto it = std::find_if(
                m_set.begin(), m_set.end(),
                [&](int socket) -> bool { return socket == master_socket; });
            if (it != m_set.end()) {
              m_set.erase(it);
            }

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
  for (int i = 0; i < msgLen; ++i) {
    Info("*****query data[{}]: {}", i, req[i]);
  }
  int rsp_length = 0;
  sft_t sft;

  int offset = modbus_get_header_length(m_ctx);
  int slave = req[offset - 1];
  int function = req[offset];
  uint16_t address = (req[offset + 1] << 8) + req[offset + 2];

  sft.slave = slave;
  sft.function = function;
  sft.t_id = m_ctx->backend->prepare_response_tid(req, &msgLen);

  auto addRespData = [&](uint16_t iv, int &regIndex) {
    iv = htons(iv);
    rsp[rsp_length++] = iv & 0xFF;
    rsp[rsp_length++] = (iv >> 8) & 0xFF;
    regIndex += 1;
  };

  switch (function) {
    case MODBUS_FC_READ_HOLDING_REGISTERS: {
      int nb = (req[offset + 3] << 8) + req[offset + 4];  //取寄存器数量
      if (nb < 1 || MODBUS_MAX_READ_REGISTERS < nb) {
        rsp_length = ResponseException(&sft, MODBUS_EXCEPTION_MAX, rsp);
        Error("recv error request, register nums {} is illegal", nb);
      } else {
        rsp_length = m_ctx->backend->build_response_basis(&sft, rsp);
        rsp[rsp_length++] = nb << 1;
        for (int i = address; i < address + nb;) {
          RegValue val;
          int rc = ModbusCenter::GetInstance().GetRegManager()->GetValue(
              i, MODBUS_FC_READ_HOLDING_REGISTERS, val);
          if (!rc) {
            addRespData(val.value, i);
          } else {
            rsp_length = ResponseException(&sft, rc, rsp);
            Error("recv error request, register addr {} is illegal", i);
            break;
          }
        }
      }
    } break;
    case MODBUS_FC_WRITE_MULTIPLE_REGISTERS: {
      int nb = (req[offset + 3] << 8) + req[offset + 4];  //写寄存器数量
      uint8_t byteNum = req[offset + 5];                  //写字节数
      if (byteNum != nb * 2) {
        rsp_length =
            ResponseException(&sft, MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE, rsp);
        Error(
            "recv error request, register-written nums to bytes {}|{} is "
            "illegal",
            nb, byteNum);
        break;
      }
      if (nb < 1 || MODBUS_MAX_WRITE_REGISTERS < byteNum) {
        rsp_length = ResponseException(&sft, MODBUS_EXCEPTION_MAX, rsp);
        Error("recv error request, register nums {} is illegal", nb);
      } else {
        rsp_length = m_ctx->backend->build_response_basis(&sft, rsp);
        rsp[rsp_length++] = req[offset + 1];
        rsp[rsp_length++] = req[offset + 2];
        rsp[rsp_length++] = ((nb << 1) >> 8) & 0xFF;
        rsp[rsp_length++] = (nb << 1) & 0xFF;

        // 写寄存器
        uint16_t spotValue[2] = {0};
        int num = 0;
        RegValue val;
        int index = 0;
        int rc = 0;
        for (int i = address; i < address + nb; ++i) {
          rc = ModbusCenter::GetInstance().GetRegManager()->GetValue(
              i, MODBUS_FC_WRITE_MULTIPLE_REGISTERS, val);
          if (rc) {
            rsp_length = ResponseException(&sft, rc, rsp);
            Error("recv error request, register addr {} is illegal", i);
            break;
          }
          if (num < 2) {
            spotValue[num] =
                (req[offset + 6 + index] << 8) + req[offset + 7 + index];
            index += 2;
          }
          ++num;
          if (num == 2) {
            if (val.isInteger) {
              int32_t value = MODBUS_GET_INT32_FROM_INT16(spotValue, 0);
              rc = controlFunc(val.resourceID, std::to_string(value));
              Info("Contorl spot {}, int value {}", val.resourceID, value);
            } else {
              float f;
              memcpy(&f, spotValue, sizeof(float));
              rc = controlFunc(val.resourceID, std::to_string(f));
              Info("Contorl spot {}, float value {}", val.resourceID, f);
            }
            if (rc) {
              rsp_length =
                  ResponseException(&sft, MODBUS_EXCEPTION_NOT_DEFINED, rsp);
              Error("control spot {] error, value {}", val.resourceID,
                    MODBUS_GET_INT32_FROM_INT16(spotValue, 0));
              break;
            }
            num = 0;
          }
        }
      }
    } break;
    default:
      rsp_length =
          ResponseException(&sft, MODBUS_EXCEPTION_ILLEGAL_FUNCTION, rsp);
      Error("recv error request, register code {} is illegal", function);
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
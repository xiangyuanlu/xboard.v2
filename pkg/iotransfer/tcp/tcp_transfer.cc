/*
 * @Description: tcp transfer 实现
 * @Author: your name
 * @Date: 2019-05-27 17:44:53
 * @LastEditTime: 2019-06-12 17:07:49
 * @LastEditors: Please set LastEditors
 */

#include<string.h>
#include<errno.h>
#include<stdio.h>
#include<unistd.h>
#include<poll.h>
#include<sys/socket.h>
#include<sys/ioctl.h>
#include<netinet/in.h>
#include<netinet/tcp.h>
#include<arpa/inet.h>
#include"transfer/macro.h"
#include"transfer/tcp_transfer.h"
#include <iostream>

#include "utils.h"

BEGIN_TRANSFER_NAMESPACE
        TcpTransfer::TcpTransfer(const char* addr, uint16_t port, int timeout) {
            memset(addr_, 0, MAX_NAME); snprintf(addr_, MAX_NAME, "%s", addr);
            port_ = port;
            timeout_ = timeout;
            socketfd_ = -1;
        }

        TcpTransfer::~TcpTransfer() {
            close(socketfd_);
            socketfd_ = -1;
        }

        int TcpTransfer::Connect() {
            int rc = ConnectNonb();
            if (rc != 0) {
                return -1;
            }
            return 0;
        }

        bool TcpTransfer::IsConnected() {
            return socketfd_!= -1;
        }

        int TcpTransfer::ConnectNonb() {
            int rc = -1;
            struct sockaddr_in addr;
            int flags = SOCK_STREAM | SOCK_NONBLOCK;
            socketfd_ = socket(PF_INET, flags, 0);
            if (socketfd_ == -1) {
                return rc;
            }
            rc = SetSockOptions();
            if (rc == -1) {
                close(socketfd_);
                socketfd_ = -1;
            }
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port_);
            addr.sin_addr.s_addr = inet_addr(addr_);
            rc = connect(socketfd_, (struct sockaddr*)&addr, sizeof(addr));
            if (rc == -1 && errno == EINPROGRESS) {
                struct pollfd pfd;
                pfd.fd = socketfd_;
                pfd.events = POLLOUT | POLLERR | POLLHUP | POLLNVAL;
                rc = poll(&pfd, 1, timeout_);
                if (rc <= 0 || pfd.revents &(POLLERR | POLLHUP | POLLNVAL)) {
                    close(socketfd_);
                    socketfd_ = -1;
                    return -1;  // TODO(error numb) timeout or failed
                }
                int optval;
                socklen_t optlen = sizeof(optval);
                rc = getsockopt(socketfd_, SOL_SOCKET, SO_ERROR, &optval, &optlen);
                if (rc == 0 && optval == 0) {
                    return 0;
                } else {
                    close(socketfd_);
                    socketfd_ = -1;
                    return -1;
                }
            }
            return rc;
        }
        int TcpTransfer::SetSockOptions() {
            int rc = -1;
            int option;
            //  set tcp no delay flag
            option = -1;
            rc  = setsockopt(socketfd_, IPPROTO_TCP, TCP_NODELAY, (const void*)&option, sizeof(int));
            if (rc == -1) {
                return rc;
            }
            return 0;
        }

        int TcpTransfer::Close() {
            if(socketfd_ != -1){
                close(socketfd_);
            }
            socketfd_ = -1;
            return 0;
        }


        bool TcpTransfer::isConnectd(){
            if(socketfd_ ==-1){
                if(Connect()==0){
                    return true;
                }
                return false;
            }
            return true;
        }


        int TcpTransfer::Send(const char* buf, size_t len) {
            if(!isConnectd()){
                return -1;
            }
            size_t transferred = 0;
            int n = 0;
            // 循环发送所有数据
            for (transferred = 0; transferred < len; transferred += n) {
                n = send(socketfd_, buf + transferred, len - transferred, 0);
                if (0 ==n || -1 == n) {  // 出错或收到EOF
                    if (n == -1 && (errno == EWOULDBLOCK || errno == ENOBUFS)) {
                        int rtn = HandleWriteReady(socketfd_, timeout_);
                        if (rtn != -1) {
                            n = 0;
                            continue;
                        }
                    }
                    Close();
                    return -1;  // TODO(jzhli) add error code
                }
            }
            return transferred;
        }

        int TcpTransfer::Flush() {
            char buf[20] ={};
            if(!isConnectd()){
                return -1;
            }
            int n = read(socketfd_,buf, sizeof(buf));
            while( n >0 ){
                 n = read(socketfd_,buf, sizeof(buf));
            }
            if(n ==0){
               Close();
               return -1;
            }
            return 0;
        }

        int TcpTransfer::Recv(char* buf, size_t len) {
            if(!isConnectd()){
                return -1;
            }
            size_t transferred = 0;
            int n = 0;
            // 循环收取所有数据
            for (transferred = 0; transferred < len; transferred += n) {
                n = recv(socketfd_, buf + transferred, len - transferred, 0);
                if (0 == n) {  // 收到EOF
                    Close();
                    return -1;
                }
                if (-1 == n) {  // 出错
                    if (n == -1 && (errno == EWOULDBLOCK)) {
                        int rtn = HandleReadReady(socketfd_, timeout_);
                        if (rtn != -1) {
                            n = 0;
                            continue;
                        }
                    }
                    return -1;  // TODO(jzhli) add error code
                }
            }
            return transferred;
        }

        int TcpTransfer::HandleReady(int fd, int timeout, int read_ready, int write_ready, int exception_ready) {
            struct pollfd pfd;
            pfd.fd = fd;
            pfd.events = read_ready ? POLLIN : 0;
            if (write_ready) {
                pfd.events |= POLLOUT;
            }
            if (exception_ready) {
                pfd.events = pfd.events | POLLERR | POLLHUP | POLLNVAL;
            }
            pfd.revents = 0;
            int rc = poll(&pfd, 1, timeout);
            switch (rc) {
                case 0:  //  超时TODO(jzhli)
                    errno = ETIME;
                case -1:  // 出错
                    return -1;
                case 1:  // 有数据
                default:
                    return rc;
            }
        }

        int TcpTransfer::HandleReadReady(int fd, int timeout) {
            return HandleReady(fd, timeout, 1, 0, 0);
        }

        int TcpTransfer::HandleWriteReady(int fd, int timeout) {
            return HandleReady(fd, timeout, 0, 1, 0);
        }

        void TcpTransfer::Destroy() {

        }

        void TcpTransfer::Reset(const std::string &param) {
          StrStrMap maps = SplitParams(param.c_str());
          memset(addr_, 0, MAX_NAME);
          snprintf(addr_, MAX_NAME, "%s", maps["ip"].c_str());
          port_ = atoi(maps["port"].c_str());
          timeout_ = atoi(maps["timeout"].c_str());

          Close();
          Connect();
        }
END_TRANSFER_NAMESPACE

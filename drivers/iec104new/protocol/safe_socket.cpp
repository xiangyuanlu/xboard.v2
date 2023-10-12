#include "safe_socket.h"

SafeSocket::SafeSocket() {
  socket = nullptr;
}

void SafeSocket::creatSocket() {
  if (socket != nullptr) {
    Socket_destroy(socket);
  }
  socket = TcpSocket_create();
}

void SafeSocket::close() {
  if (socket != nullptr) {
    Socket_destroy(socket);
    socket = nullptr;
  }
}

SafeSocket::~SafeSocket() {
  if (socket != nullptr) {
    Socket_destroy(socket);
    socket = nullptr;
  }
}

Socket SafeSocket::get() {
  return socket;
}
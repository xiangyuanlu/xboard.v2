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

SafeSocket::~SafeSocket() {
  if (socket != nullptr) {
    Socket_destroy(socket);
    socket = nullptr;
  }
}

Socket SafeSocket::get() {
  return socket;
}
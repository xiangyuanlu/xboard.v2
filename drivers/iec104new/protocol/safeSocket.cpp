#include "safeSocket.h"

SafeSocket::SafeSocket() {
  socket = TcpSocket_create();
}

SafeSocket::~SafeSocket() {
  if (socket != nullptr) {
    Socket_destroy(socket);
  }
}

Socket SafeSocket::get() {
  return socket;
}
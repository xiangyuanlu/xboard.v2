#pragma once

#include "hal/inc/hal_socket.h"

/*对下层socket指针作简单封装，不要主动调用Socket_destroy*/
class SafeSocket {
 private:
  Socket socket;

 public:
  SafeSocket(/* args */);
  void creatSocket();
  void close();
  Socket get();
  ~SafeSocket();
};
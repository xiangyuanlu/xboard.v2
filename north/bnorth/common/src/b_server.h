// B接口服务端
#pragma once

// #include "b_handler.h"
#include "cinatra.hpp"

namespace xbrother {
namespace xboard {

class BServer {
 public:
  BServer();
  ~BServer();
   int Init(/*const std::shared_ptr<BHandler>& processHandler*/);
  int Start();
  int Stop();

 private:
  std::unique_ptr<cinatra::http_server> m_http_server;
  //std::shared_ptr<BHandler> m_handler;
};

}  // namespace xboard
}  // namespace xbrother
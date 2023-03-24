// B接口服务端
#pragma once
#include "b_handler.h"

namespace xbrother {
namespace xboard {
class BServer {
 public:
  BServer();
  ~BServer();
  int Init();
  int Start();
  int Stop();

 private:
  std::unique_ptr<cinatra::http_server> m_http_server;
  BHandler m_handler;
};

}  // namespace xboard
}  // namespace xbrother
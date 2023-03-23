#include "b_server.h"

#include "b_handler.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

using namespace std;

BServer::BServer() {}

BServer::~BServer() {}

int BServer::Init() {
  int processorNum = 4;
  m_http_server = make_unique<cinatra::http_server>(processorNum);
  m_http_server
      ->set_http_handler<cinatra::http_method::GET, cinatra::http_method::POST>(
          "/",
          [this](const cinatra::request &req, cinatra::response &res) mutable {
            m_recHandler.Receive(req, res);
          });
}

int BServer::Start() {
  string_view port = "8090";
  if (!m_http_server->listen(port)) {
    return NORTH_BIND_PORT_ERROR;
  }
  m_http_server->run();
}

int BServer::Stop() { m_http_server->stop(); }

}  // namespace xboard
}  // namespace xbrother

#include "soap_server.h"

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

using namespace std;

SoapServer::SoapServer() {}

SoapServer::~SoapServer() {}

bool SoapServer::Init() { return true; }

bool SoapServer::Start() {}

bool SoapServer::Stop() {}

void SoapServer::InitHttpServer() {
  int processorNum = 4;
  m_http_server = make_unique<cinatra::http_server>(processorNum);
  m_http_server->set_http_handler<cinatra::http_method::GET,
                                  cinatra::http_method::POST>(
      "/", [this](const cinatra::request &req, cinatra::response &res) mutable {
        string result;
        Process(req.body(), result);
        res.set_status_and_content(cinatra::status_type::ok, std::move(result));
      });
}

bool SoapServer::StartHttpServer() {
  string_view port = "8090";
  if (!m_http_server->listen(port)) {
    return NORTH_BIND_PORT_ERROR;
  }
  m_http_server->run();
}

bool SoapServer::StopHttpServer() {
  m_http_server->stop();
  return true;
}

void SoapServer::Process(const std::string_view &req, std::string &res) {
  SoapMessage SoapMessage = m_SoapMessageAdapter->Decode(req);
  SoapMessage.GetPkType();
}

}  // namespace xboard
}  // namespace xbrother
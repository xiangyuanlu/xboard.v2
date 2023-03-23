#include "b_handler.h"

namespace xbrother {
namespace xboard {
using namespace std;

void BRecHandler::Receive(const cinatra::request &req, cinatra::response &res) {
  tinyxml2::XMLDocument xmlReq, xmlRsp;
  BSoap &soap = BSoap::GetInstance();
  string pk_type;
  auto reqInfoNode = soap.GetInfo(req.body(), xmlReq, pk_type);
  auto procFuncIt = m_type2func.find(pk_type);
  if (procFuncIt != m_type2func.end()) {
    procFuncIt->second(reqInfoNode, soap.CreateInfo(xmlRsp, "Response"));
  } else {
    soap.BuildResponse(xmlRsp, 0);
  }
  tinyxml2::XMLPrinter printer;
  xmlRsp.Accept(&printer);
  res.set_status_and_content(cinatra::status_type::ok, printer.CStr());
}
}  // namespace xboard
}  // namespace xbrother

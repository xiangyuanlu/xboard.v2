#include "b_handler.h"

namespace xbrother {
namespace xboard {
using namespace std;

void BHandler::Process(const cinatra::request &req, cinatra::response &res) {
  tinyxml2::XMLDocument xmlReq, xmlRsp;
  BSoap &soap = BSoap::GetInstance();
  pair<string, int> pk_type;
  auto reqInfoNode = soap.GetInfo(req.body(), xmlReq, pk_type);
  //回包报文，PkType为 {收包Name}_ACK,Code为{收包Code}+1
  pk_type.first += "_ACK";
  pk_type.second++;
  auto respInfoNode = soap.CreateInfo(xmlRsp, pk_type, "Response");
  auto procFuncIt = m_type2func.find(pk_type);
  if (procFuncIt != m_type2func.end()) {
    procFuncIt->second(reqInfoNode, respInfoNode);
  } else {
    m_defaultErrorFunc(respInfoNode);
  }
  tinyxml2::XMLPrinter printer;
  xmlRsp.Accept(&printer);
  res.set_status_and_content(cinatra::status_type::ok, printer.CStr());
}
}  // namespace xboard
}  // namespace xbrother

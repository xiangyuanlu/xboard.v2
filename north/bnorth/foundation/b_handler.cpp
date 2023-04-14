#include "b_handler.h"

#include "b_soap.h"

namespace xbrother {
namespace xboard {
using namespace std;

BHandler::~BHandler() {}

bool BHandler::Init() {
  m_defaultErrorFunc = [](tinyxml2::XMLElement *respInfo) {
    auto errResult = respInfo->InsertNewChildElement("Result");
    errResult->SetText(0);
    auto errCause = respInfo->InsertNewChildElement("FailureCause");
    errCause->SetText("No Response");
  };
  return true;
}

void BHandler::Process(const string_view &req, std::string &res) {
  tinyxml2::XMLDocument xmlReq, xmlRsp;
  BSoap &soap = BSoap::GetInstance();
  pair<string, int> pk_type;
  auto reqInfoNode = soap.GetSCRequest(req, xmlReq, pk_type);
  //回包报文，PkType为 {收包Name}_ACK,Code为{收包Code}+1
  pk_type.first += "_ACK";
  pk_type.second++;
  auto respInfoNode = soap.BuildSCResponse(xmlRsp, pk_type);
  if (!reqInfoNode || !respInfoNode)
    m_defaultErrorFunc(respInfoNode);
  else {
    auto procFuncIt = m_type2func.find(pk_type.first);
    if (procFuncIt != m_type2func.end()) {
      procFuncIt->second(reqInfoNode, respInfoNode);
    } else {
      m_defaultErrorFunc(respInfoNode);
    }
  }

  tinyxml2::XMLPrinter printer;
  xmlRsp.Accept(&printer);
  res = printer.CStr();
}

}  // namespace xboard
}  // namespace xbrother

#include <iostream>

#include "../../foundation/b_server.h"
#include "../../foundation/b_soap.h"
using namespace xbrother::xboard;
using namespace std;

class MyHandler : public BHandler {
 public:
  bool Init() final;
};

bool MyHandler::Init() {
  m_type2func["LOGIN_ACK"] = [](tinyxml2::XMLElement* reqInfo,
                                tinyxml2::XMLElement* respInfo) {
    auto userName = respInfo->InsertNewChildElement("UserName");
    userName->SetText("unit test");
    auto loginTime = respInfo->InsertNewChildElement("LoginTime");
    loginTime->SetText(time(0));
  };
  m_defaultErrorFunc = [](tinyxml2::XMLElement* respInfo) {
    auto errResult = respInfo->InsertNewChildElement("Result");
    errResult->SetText(0);
    auto errCause = respInfo->InsertNewChildElement("FailureCause");
    errCause->SetText("No Response");
  };
  return true;
}

int main() {
  BSoap::GetInstance().Init();
  shared_ptr<BHandler> processHandler = make_shared<MyHandler>();
  processHandler->Init();
  BServer server;
  server.Init(processHandler);
  server.Start();
}

#include "../../webservice/soap_server.h"
#include "sample_struct.h"

using namespace xbrother::xboard;
using namespace std;

//必须定义XML序列化方式!必须定义XML序列化方式!必须定义XML序列化方式!
//放在XML Text中的例子：
// XPACK(0(UserName, PassWord, FSUID, FSUIP, FSUMAC, FSUVER, Code));
//放在XML Attribute中的例子：
// XPACK(X(F(ATTR), UserName, PassWord, FSUID, FSUIP, FSUMAC, FSUVER, Code));

std::shared_ptr<UserData> TestFunc(const std::shared_ptr<UserData>& req) {
  LoginInfo userInfo;
  req->GetObject(userInfo);

  //业务********
  userInfo.Print();
  //********业务

  //允许无附加返回信息
  // return nullptr;

  CommonRespInfo resp;
  return std::make_shared<UserData>(resp, "Info");
}

std::string ReadFile(const string& path) {
  ifstream ifs(path);
  stringstream buffer;
  buffer << ifs.rdbuf();
  return buffer.str();
}

int main() {
  auto cfg = make_shared<SoapServerConf>();
  cfg->address = "services/FSUService";
  cfg->port = "8090";
  cfg->threadNum = 4;
  cfg->msgTempConf.inputTemplate = ReadFile(
      "/home/xbrother/projects/xboard.v2/north/bnorth/test/webservice_test/"
      "inputTemplate.xml");
  cfg->msgTempConf.outputTemplate = ReadFile(
      "/home/xbrother/projects/xboard.v2/north/bnorth/test/webservice_test/"
      "outputTemplate.xml");
  SoapServer server;
  if (!server.Init(cfg)) cout << "Init server falied" << endl;

  server.AddRoute("LOGIN", {"LOGIN_ACK", "102"},
                  std::bind(&TestFunc, std::placeholders::_1));

  if (!server.Start()) cout << "Start server falied" << endl;
  cout << "Start server success" << endl;
}

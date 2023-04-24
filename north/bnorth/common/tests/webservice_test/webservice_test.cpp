#include <thread>

#include "../../webservice/soap_server.h"
#include "sample_struct.h"

using namespace xbrother::xboard;
using namespace std;

std::shared_ptr<UserData> TestFunc(const std::shared_ptr<UserData>& req) {
  LoginInfo userInfo;
  req->GetObject(userInfo);

  //业务********
  userInfo.Print();
  //********业务
  CommonRespInfo resp;
  auto respTime = std::time(nullptr);
  resp.FailureCause = "response time: " + string(ctime(&respTime));
  //允许无附加返回信息
  // return nullptr;

  return std::make_shared<UserData>(resp, "Info");
}

std::string ReadFile(const string& path) {
  ifstream ifs(path);
  stringstream buffer;
  buffer << ifs.rdbuf();
  return buffer.str();
}

int main() {
  //初始化配置
  auto cfg = make_shared<SoapServerConf>();
  //注意：B接口的交互的url一般都是这个格式如xxx.xxx.xxx.xxx:8080/services/SUService
  //但是它规范里面没说！！！
  cfg->address = "/services/SUService";
  cfg->port = "8080";
  cfg->threadNum = 4;
  cfg->msgTempConf.inputTemplate = ReadFile(
      "/home/xbrother/projects/xboard.v2/north/bnorth/common/tests/"
      "webservice_test/inputTemplate.xml");
  cfg->msgTempConf.outputTemplate = ReadFile(
      "/home/xbrother/projects/xboard.v2/north/bnorth/common/tests/"
      "webservice_test/outputTemplate.xml");

  SoapServer server;
  if (!server.Init(cfg)) cout << "Init server falied" << endl;

  server.AddRoute("LOGIN", {"LOGIN_ACK", "102"},
                  std::bind(&TestFunc, std::placeholders::_1));

  auto asyncStart = [&]() {
    pthread_setname_np(pthread_self(), "soap_server");
    if (!server.Start()) cout << "Start server falied" << endl;
  };

  std::thread th(asyncStart);
  th.detach();

  cout << "started server, typing keyword to control:" << endl
       << "p: stop; r: restart; q:quit" << endl;
  string input;
  while (cin >> input) {
    if (input == "p") {
      server.Stop();
      cout << "stop server" << endl;
    }
    if (input == "r") {
      server.Stop();
      std::thread th(asyncStart);
      th.detach();
      cout << "restart server" << endl;
    }
    if (input == "q") {
      cout << "quit test" << endl;
      return 0;
    }
  }
}
